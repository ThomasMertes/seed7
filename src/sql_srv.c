/********************************************************************/
/*                                                                  */
/*  sql_srv.c    Database access functions for MS SQL-Server.       */
/*  Copyright (C) 1989 - 2020  Thomas Mertes                        */
/*                                                                  */
/*  This file is part of the Seed7 Runtime Library.                 */
/*                                                                  */
/*  The Seed7 Runtime Library is free software; you can             */
/*  redistribute it and/or modify it under the terms of the GNU     */
/*  Lesser General Public License as published by the Free Software */
/*  Foundation; either version 2.1 of the License, or (at your      */
/*  option) any later version.                                      */
/*                                                                  */
/*  The Seed7 Runtime Library is distributed in the hope that it    */
/*  will be useful, but WITHOUT ANY WARRANTY; without even the      */
/*  implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR */
/*  PURPOSE.  See the GNU Lesser General Public License for more    */
/*  details.                                                        */
/*                                                                  */
/*  You should have received a copy of the GNU Lesser General       */
/*  Public License along with this program; if not, write to the    */
/*  Free Software Foundation, Inc., 51 Franklin Street,             */
/*  Fifth Floor, Boston, MA  02110-1301, USA.                       */
/*                                                                  */
/*  Module: Seed7 Runtime Library                                   */
/*  File: seed7/src/sql_srv.c                                       */
/*  Changes: 2019, 2020  Thomas Mertes                              */
/*  Content: Database access functions for MS SQL-Server.           */
/*                                                                  */
/********************************************************************/

#define LOG_FUNCTIONS 0
#define VERBOSE_EXCEPTIONS 0

#define LOG_CLI_FUNCTIONS 0

#include "version.h"

#define SIZEOF_SQLWCHAR SQL_SERVER_SIZEOF_SQLWCHAR

#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "time.h"
#include "limits.h"
#ifdef SQL_SERVER_INCLUDE
#if SQL_SERVER_INCLUDE_WINDOWS_H
#include "windows.h"
#endif
#include SQL_SERVER_INCLUDE
#if SQL_SERVER_INCLUDE_SQLEXT_H
#include "sqlext.h"
#endif
#endif

#include "common.h"
#include "striutl.h"
#include "heaputl.h"
#include "numutl.h"
#include "str_rtl.h"
#include "tim_rtl.h"
#include "big_drv.h"
#include "rtl_err.h"
#include "dll_drv.h"
#include "sql_base.h"
#include "sql_drv.h"

#ifdef SQL_SERVER_INCLUDE

#ifdef SQL_SERVER_DLL
#define CLI_DLL SQL_SERVER_DLL
#endif

#define loadBaseDlls()
#if FREETDS_SQL_SERVER_CONNECTION
#define WIDE_CHARS_SUPPORTED 1
#define TINY_INT_IS_UNSIGNED 1
#endif
#define INTERVAL_FRACTION_PRECISION 9

#include "sql_cli.c"

typedef struct {
    SQLWCHAR *server;
    memSizeType serverLength;
    intType port;
    SQLWCHAR *database;
    memSizeType databaseLength;
    SQLWCHAR *uid;
    memSizeType uidLength;
    SQLWCHAR *pwd;
    memSizeType pwdLength;
    SQLWCHAR *connectionString;
    memSizeType connectionStringLength;
  } connectDataRecordSrv, *connectDataType;

#define DEFAULT_PORT 1433



static SQLWCHAR *getQuotedSqlWStri (const const_striType stri,
    memSizeType *length, errInfoType *err_info)

  {
    intType closingBracePos;
    memSizeType quotedStriLength;
    striType quotedStri;
    memSizeType pos;
    memSizeType quotedPos;
    SQLWCHAR *quotedSqlWStri;

  /* getQuotedSqlWStri */
    if (unlikely(strChPos(stri, (charType) '\0') != 0)) {
      *err_info = RANGE_ERROR;
      quotedSqlWStri = NULL;
    } else if (strChPos(stri, (charType) ';') != 0 ||
               (stri->size != 0 && (stri->mem[0] == '{' ||
                                    stri->mem[0] == ' ' ||
                                    stri->mem[stri->size - 1] == ' '))) {
      /* Wrapping in braces (quoting) is needed. */
      quotedStriLength = stri->size + 2;
      closingBracePos = strChPos(stri, (charType) '}');
      while (closingBracePos != 0) {
        quotedStriLength++;
        closingBracePos = strChIPos(stri, (charType) '}', closingBracePos);
      } /* while */
      if (unlikely(!ALLOC_STRI_CHECK_SIZE(quotedStri, quotedStriLength) )) {
        *err_info = MEMORY_ERROR;
        quotedSqlWStri = NULL;
      } else {
        quotedStri->size = quotedStriLength;
        quotedStri->mem[0] = '{';
        quotedPos = 1;
        for (pos = 0; pos < stri->size; pos++) {
          if (stri->mem[pos] == '}') {
            quotedStri->mem[quotedPos] = '}';
            quotedPos++;
          } /* if */
          quotedStri->mem[quotedPos] = stri->mem[pos];
          quotedPos++;
        } /* for */
        quotedStri->mem[quotedPos] = '}';
        quotedSqlWStri = stri_to_sqlwstri(quotedStri, length, err_info);
        FREE_STRI(quotedStri);
      } /* if */
    } else {
      quotedSqlWStri = stri_to_sqlwstri(stri, length, err_info);
    } /* if */
    return quotedSqlWStri;
  } /* getQuotedSqlWStri */



static boolType createConnectionString (connectDataType connectData,
    errInfoType *err_info)

  {
    const SQLWCHAR serverKey[] = {'S', 'E', 'R', 'V', 'E', 'R', '=', '\0'};
    const SQLWCHAR databaseKey[] = {'D', 'A', 'T', 'A', 'B', 'A', 'S', 'E', '=', '\0'};
    const SQLWCHAR localhost[] = {'l', 'o', 'c', 'a', 'l', 'h', 'o', 's', 't', '\0'};
    const SQLWCHAR uidKey[] = {'U', 'I', 'D', '=', '\0'};
    const SQLWCHAR pwdKey[] = {'P', 'W', 'D', '=', '\0'};
    const SQLWCHAR *server;
    memSizeType serverLength;
    char portName[1 + INTTYPE_DECIMAL_SIZE + NULL_TERMINATION_LEN];
    memSizeType portNameLength;
    memSizeType connectionStringLength;
    SQLWCHAR *connectionString;
    memSizeType pos = 0;

  /* createConnectionString */
    logFunction(printf("createConnectionString([server=\"%s\", port=" FMT_D,
                       sqlwstriAsUnquotedCStri(connectData->server),
                       connectData->port);
                printf(", database=\"%s\"])\n",
                       sqlwstriAsUnquotedCStri(connectData->database)););
    if (connectData->serverLength == 0) {
      server = localhost;
      serverLength = STRLEN(localhost);
    } else {
      server = connectData->server;
      serverLength = connectData->serverLength;
    } /* if */
    if (connectData->port == 0) {
#if SPECIFY_SQL_SERVER_PORT_EXPLICIT
      portNameLength = (memSizeType) sprintf(portName, ",%d", DEFAULT_PORT);
#else
      portNameLength = 0;
#endif
    } else {
      portNameLength = (memSizeType) sprintf(portName, "," FMT_D, connectData->port);
    } /* if */
    connectData->connectionString = NULL;
    connectData->connectionStringLength = 0;

    if (unlikely(connectData->serverLength > SHRT_MAX ||
                 connectData->databaseLength > SHRT_MAX ||
                 connectData->uidLength > SHRT_MAX ||
                 connectData->pwdLength > SHRT_MAX)) {
      *err_info = RANGE_ERROR;
    } else {
      connectionStringLength = STRLEN(serverKey) + serverLength + portNameLength +
                               1 + STRLEN(databaseKey) + connectData->databaseLength;
      if (connectData->uidLength != 0) {
        connectionStringLength += 1 + STRLEN(uidKey) + connectData->uidLength;
      } /* if */
      if (connectData->pwdLength != 0) {
        connectionStringLength += 1 + STRLEN(pwdKey) + connectData->pwdLength;
      } /* if */

      if (unlikely(connectionStringLength > SHRT_MAX)) {
        *err_info = RANGE_ERROR;
      } else if (unlikely(!ALLOC_SQLWSTRI(connectionString, connectionStringLength))) {
        *err_info = MEMORY_ERROR;
      } else {
        connectData->connectionString = connectionString;
        connectData->connectionStringLength = connectionStringLength;

        memcpy(&connectionString[pos], serverKey, STRLEN(serverKey) * sizeof(SQLWCHAR));
        pos += STRLEN(serverKey);
        if (server[0] == '{') {
          memcpy(&connectionString[pos], server, (serverLength - 1) * sizeof(SQLWCHAR));
          pos += serverLength - 1;
          memcpy_to_sqlwstri(&connectionString[pos], portName, portNameLength);
          pos += portNameLength;
          connectionString[pos] = '}';
          pos++;
        } else {
          memcpy(&connectionString[pos], server, serverLength * sizeof(SQLWCHAR));
          pos += serverLength;
          memcpy_to_sqlwstri(&connectionString[pos], portName, portNameLength);
          pos += portNameLength;
        } /* if */

        connectionString[pos++] = ';';
        memcpy(&connectionString[pos], databaseKey, STRLEN(databaseKey) * sizeof(SQLWCHAR));
        pos += STRLEN(databaseKey);
        memcpy(&connectionString[pos], connectData->database, connectData->databaseLength * sizeof(SQLWCHAR));
        pos += connectData->databaseLength;

        if (connectData->uidLength != 0) {
          connectionString[pos++] = ';';
          memcpy(&connectionString[pos], uidKey, STRLEN(uidKey) * sizeof(SQLWCHAR));
          pos += STRLEN(uidKey);
          memcpy(&connectionString[pos], connectData->uid, connectData->uidLength * sizeof(SQLWCHAR));
          pos += connectData->uidLength;
        } /* if */

        logFunction(connectionString[pos] = '\0';
                    printf("createConnectionString --> TRUE (connectionString=\"%s%s\")\n",
                           sqlwstriAsUnquotedCStri(connectionString),
                           connectData->pwdLength != 0 ? ";PWD=*" : ""););

        if (connectData->pwdLength != 0) {
          connectionString[pos++] = ';';
          memcpy(&connectionString[pos], pwdKey, STRLEN(pwdKey) * sizeof(SQLWCHAR));
          pos += STRLEN(pwdKey);
          memcpy(&connectionString[pos], connectData->pwd, connectData->pwdLength * sizeof(SQLWCHAR));
          pos += connectData->pwdLength;
        } /* if */

        connectionString[pos] = '\0';
      } /* if */
    } /* if */
    logFunctionIfTrue(*err_info != OKAY_NO_ERROR,
                      printf("createConnectionString --> FALSE\n"););
    return *err_info == OKAY_NO_ERROR;
  } /* createConnectionString */



static const SQLWCHAR *wstriSearchCh (const SQLWCHAR *str, const SQLWCHAR ch)

  { /* wstriSearchCh */
    for (; *str != ch; str++) {
      if (*str == (const SQLWCHAR) 0) {
        return NULL;
      } /* if */
    } /* for */
    return str;
  } /* wstriSearchCh */



static const SQLWCHAR *wstriSearch (const SQLWCHAR *haystack, const SQLWCHAR *needle)

  {
    const SQLWCHAR *sc1;
    const SQLWCHAR *sc2;

  /* wstriSearch */
    if (*needle == (const SQLWCHAR) 0) {
      return haystack;
    } else {
      for (; (haystack = wstriSearchCh(haystack, *needle)) != NULL; haystack++) {
        for (sc1 = haystack, sc2 = needle; ; ) {
          if (*++sc2 == (const SQLWCHAR) 0) {
            return haystack;
          } else if (*++sc1 != *sc2) {
            break;
          } /* if */
        } /* for */
      } /* for */
    } /* if */
    return NULL;
  } /* wstriSearch */



static boolType connectToServer (connectDataType connectData,
    SQLHDBC sql_connection, const SQLWCHAR *server, memSizeType serverLength)

  {
    const SQLWCHAR serverKey[] = {'S', 'E', 'R', 'V', 'E', 'R', '=', '\0'};
    const SQLWCHAR databaseKey[] = {'D', 'A', 'T', 'A', 'B', 'A', 'S', 'E', '=', '\0'};
    const SQLWCHAR uidKey[] = {'U', 'I', 'D', '=', '\0'};
    const SQLWCHAR pwdKey[] = {'P', 'W', 'D', '=', '\0'};
    memSizeType connectionStringLength;
    SQLWCHAR *inConnectionString;
    memSizeType pos = 0;
    SQLWCHAR outConnectionString[4096];
    SQLSMALLINT outConnectionStringLength = 0;
    SQLRETURN returnCode;
    boolType okay = TRUE;

  /* connectToServer */
    logFunction(printf("connectToServer(*, " FMT_U_MEM ", \"%s\", " FMT_U_MEM ")\n",
                       (memSizeType) sql_connection,
                       sqlwstriAsUnquotedCStri(server), serverLength););
    if (unlikely(serverLength > SHRT_MAX ||
                 connectData->databaseLength > SHRT_MAX ||
                 connectData->uidLength > SHRT_MAX ||
                 connectData->pwdLength > SHRT_MAX)) {
      okay = FALSE;
    } else {
      connectionStringLength = STRLEN(serverKey) + serverLength;
      if (connectData->databaseLength != 0) {
        connectionStringLength += 1 + STRLEN(databaseKey) + connectData->databaseLength;
      } /* if */
      if (connectData->uidLength != 0) {
        connectionStringLength += 1 + STRLEN(uidKey) + connectData->uidLength;
      } /* if */
      if (connectData->pwdLength != 0) {
        connectionStringLength += 1 + STRLEN(pwdKey) + connectData->pwdLength;
      } /* if */
      if (unlikely(connectionStringLength > SHRT_MAX ||
                   !ALLOC_SQLWSTRI(inConnectionString, connectionStringLength))) {
        okay = FALSE;
      } else {
        memcpy(&inConnectionString[pos], serverKey, STRLEN(serverKey) * sizeof(SQLWCHAR));
        pos += STRLEN(serverKey);
        memcpy(&inConnectionString[pos], server, serverLength * sizeof(SQLWCHAR));
        pos += serverLength;
        if (connectData->databaseLength != 0) {
          inConnectionString[pos++] = ';';
          memcpy(&inConnectionString[pos], databaseKey, STRLEN(databaseKey) * sizeof(SQLWCHAR));
          pos += STRLEN(databaseKey);
          memcpy(&inConnectionString[pos], connectData->database, connectData->databaseLength * sizeof(SQLWCHAR));
          pos += connectData->databaseLength;
        } /* if */
        if (connectData->uidLength != 0) {
          inConnectionString[pos++] = ';';
          memcpy(&inConnectionString[pos], uidKey, STRLEN(uidKey) * sizeof(SQLWCHAR));
          pos += STRLEN(uidKey);
          memcpy(&inConnectionString[pos], connectData->uid, connectData->uidLength * sizeof(SQLWCHAR));
          pos += connectData->uidLength;
        } /* if */
        if (connectData->pwdLength != 0) {
          inConnectionString[pos++] = ';';
          memcpy(&inConnectionString[pos], pwdKey, STRLEN(pwdKey) * sizeof(SQLWCHAR));
          pos += STRLEN(pwdKey);
          memcpy(&inConnectionString[pos], connectData->pwd, connectData->pwdLength * sizeof(SQLWCHAR));
          pos += connectData->pwdLength;
        } /* if */
        inConnectionString[pos] = '\0';
        logMessage(printf("inConnectionString: %s\n",
                          sqlwstriAsUnquotedCStri(inConnectionString)););
        outConnectionString[0] = '\0';
        logMessage(printf("connectToServer: SQLDriverConnectW(" FMT_U_MEM
                          ", NULL, " FMT_U_MEM ", " FMT_U_MEM ", " FMT_U_MEM
                          ", " FMT_U_MEM ", %d, SQL_DRIVER_NOPROMPT)\n",
                          (memSizeType) sql_connection,
                          (memSizeType) inConnectionString,
                          pos,
                          (memSizeType) outConnectionString,
                          sizeof(outConnectionString) / sizeof(SQLWCHAR),
                          (int) outConnectionStringLength););
        returnCode = SQLDriverConnectW(sql_connection,
                                       NULL, /* GetDesktopWindow(), */
                                       (SQLWCHAR *) inConnectionString,
                                       (SQLSMALLINT) pos,
                                       outConnectionString,
                                       sizeof(outConnectionString) / sizeof(SQLWCHAR),
                                       &outConnectionStringLength,
                                       SQL_DRIVER_NOPROMPT);
        /* printf("returnCode: %d\n", returnCode); */
        logMessage(printf("outConnectionString: %s\n",
                          sqlwstriAsUnquotedCStri(outConnectionString)););
        if (unlikely(returnCode != SQL_SUCCESS &&
                     returnCode != SQL_SUCCESS_WITH_INFO)) {
          setDbErrorMsg("connectToServer", "SQLDriverConnectW",
                        SQL_HANDLE_DBC, sql_connection);
          logError(printf("connectToServer: SQLDriverConnectW:\n%s\n",
                          dbError.message););
          okay = FALSE;
        } /* if */
        UNALLOC_SQLWSTRI(inConnectionString, connectionStringLength);
      } /* if */
    } /* if */
    logFunction(printf("connectToServer --> %s\n", okay ? "TRUE" : "FALSE"););
    return okay;
  } /* connectToServer */



static boolType connectToLocalServer (connectDataType connectData,
    SQLHDBC sql_connection)

  {
    const SQLWCHAR serverKey[] = {'S', 'E', 'R', 'V', 'E', 'R', '\0'};
    SQLWCHAR inConnectionString[1];
    SQLWCHAR outConnectionString[4096];
    SQLSMALLINT outConnectionStringLength;
    const SQLWCHAR *posFound;
    const SQLWCHAR *server;
    memSizeType serverNameLength;
    SQLWCHAR *serverName;
    boolType lastServer;
    SQLRETURN returnCode;
    boolType triedToConnect = FALSE;
    boolType okay = FALSE;

  /* connectToLocalServer */
    logFunction(printf("connectToLocalServer(*, " FMT_U_MEM ")\n",
                       (memSizeType) sql_connection););
    inConnectionString[0] = '\0';
    logMessage(printf("inConnectionString: %s\n",
                      sqlwstriAsUnquotedCStri(inConnectionString)););
    outConnectionString[0] = '\0';
    returnCode = SQLBrowseConnectW(sql_connection,
                                   (SQLWCHAR *) inConnectionString,
                                   (SQLSMALLINT) 0,
                                   outConnectionString,
                                   sizeof(outConnectionString) / sizeof(SQLWCHAR),
                                   &outConnectionStringLength);
    logMessage(printf("returnCode: %d\n", returnCode);
               printf("outConnectionString: %s\n",
                      sqlwstriAsUnquotedCStri(outConnectionString)););
    if (returnCode == SQL_SUCCESS ||
        returnCode == SQL_SUCCESS_WITH_INFO ||
        returnCode == SQL_NEED_DATA) {
      SQLDisconnect(sql_connection);
      posFound = wstriSearch(outConnectionString, serverKey);
      if (posFound != NULL) {
        posFound += STRLEN(serverKey);
        while (*posFound != '=' && *posFound != '\0') {
          posFound++;
        } /* while */
        if (*posFound == '=') {
          posFound++;
          if (*posFound == '{') {
            posFound++;
          } /* if */
          do {
            server = posFound;
            while (*posFound != ',' && *posFound != '}' &&
                   *posFound != ';' && *posFound != '\0') {
              posFound++;
            } /* while */
            lastServer = *posFound != ',';
            if (server != posFound) {
              /* Only try to connect if the server name is not empty. */
              serverNameLength = (memSizeType) (posFound - server);
              if (ALLOC_SQLWSTRI(serverName, serverNameLength)) {
                memcpy(serverName, server, serverNameLength * sizeof(SQLWCHAR));
                serverName[serverNameLength] = '\0';
                logMessage(printf("check for server: %s\n",
                                  sqlwstriAsUnquotedCStri(serverName)););
                okay = connectToServer(connectData, sql_connection,
                                       serverName, serverNameLength);
                triedToConnect = TRUE;
                UNALLOC_SQLWSTRI(serverName, serverNameLength);
              } /* if */
            } /* if */
            posFound++;
          } while (!okay && !lastServer);
        } /* if */
      } /* if */
    } /* if */
    if (!triedToConnect) {
      dbLibError("connectToLocalServer", "SQLBrowseConnectW",
                 "No local database server found.\n");
      logError(printf("connectToLocalServer: SQLBrowseConnectW:\n%s\n",
                      dbError.message););
    } /* if */
    logFunction(printf("connectToLocalServer --> %s\n", okay ? "TRUE" : "FALSE"););
    return okay;
  } /* connectToLocalServer */



static databaseType doOpenSqlServer (connectDataType connectData, errInfoType *err_info)

  {
    SQLHENV sql_environment = NULL;
    SQLHDBC sql_connection = NULL;
    boolType okay;
    SQLRETURN returnCode = SQL_ERROR;
    SQLSMALLINT outConnectionStringLength = 0;
    SQLWCHAR outConnectionString[4096];
    databaseType database;

  /* doOpenSqlServer */
    logFunction(printf("doOpenSqlServer(*, %d)\n", *err_info););
    if (unlikely(connectData->databaseLength > SHRT_MAX ||
                 connectData->uidLength > SHRT_MAX ||
                 connectData->pwdLength > SHRT_MAX ||
                 connectData->connectionStringLength > SHRT_MAX)) {
      *err_info = MEMORY_ERROR;
      database = NULL;
    } else {
      *err_info = prepareSqlConnection(&sql_environment, &sql_connection);
      if (unlikely(*err_info != OKAY_NO_ERROR)) {
        database = NULL;
      } else {
        if (connectData->serverLength == 0 && connectData->port == 0 &&
            FUNCTION_PRESENT(SQLBrowseConnectW)) {
          okay = connectToLocalServer(connectData, sql_connection);
        } else {
          okay = FALSE;
        } /* if */
        if (!okay && connectData->databaseLength != 0) {
          /* The connection string must contain a database name. */
          logMessage(printf("inConnectionString: %s\n",
                            sqlwstriAsUnquotedCStri(connectData->connectionString)););
          outConnectionString[0] = '\0';
          logMessage(printf("doOpenSqlServer: SQLDriverConnectW(" FMT_U_MEM
                            ", NULL, " FMT_U_MEM ", " FMT_U_MEM ", " FMT_U_MEM
                            ", " FMT_U_MEM ", %d, SQL_DRIVER_NOPROMPT)\n",
                            (memSizeType) sql_connection,
                            (memSizeType) connectData->connectionString,
                            connectData->connectionStringLength,
                            (memSizeType) outConnectionString,
                            sizeof(outConnectionString) / sizeof(SQLWCHAR),
                            (int) outConnectionStringLength););
          returnCode = SQLDriverConnectW(sql_connection,
                                         NULL, /* GetDesktopWindow(), */
                                         (SQLWCHAR *) connectData->connectionString,
                                         (SQLSMALLINT) connectData->connectionStringLength,
                                         outConnectionString,
                                         sizeof(outConnectionString) / sizeof(SQLWCHAR),
                                         &outConnectionStringLength,
                                         SQL_DRIVER_NOPROMPT);
          logMessage(printf("returnCode: %d\n", returnCode);
                     printf("outConnectionString: %s\n",
                            sqlwstriAsUnquotedCStri(outConnectionString)););
          if (unlikely(returnCode != SQL_SUCCESS &&
                       returnCode != SQL_SUCCESS_WITH_INFO)) {
            setDbErrorMsg("sqlOpenSqlServer", "SQLDriverConnectW",
                          SQL_HANDLE_DBC, sql_connection);
            logError(printf("sqlOpenSqlServer: SQLDriverConnectW:\n%s\n",
                            dbError.message););
            okay = FALSE;
          } else {
            okay = TRUE;
          } /* if */
        } /* if */
        if (unlikely(!okay)) {
          *err_info = DATABASE_ERROR;
          SQLFreeHandle(SQL_HANDLE_DBC, sql_connection);
          SQLFreeHandle(SQL_HANDLE_ENV, sql_environment);
          database = NULL;
        } else {
          database = createDbRecord(sql_environment, sql_connection, DB_CATEGORY_SQL_SERVER, err_info);
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("doOpenSqlServer --> " FMT_U_MEM " (err_info=%d)\n",
                       (memSizeType) database, *err_info););
    return database;
  } /* doOpenSqlServer */



databaseType sqlOpenSqlServer (const const_striType host, intType port,
    const const_striType dbName, const const_striType user,
    const const_striType password)

  {
    connectDataRecordSrv connectData;
    errInfoType err_info = OKAY_NO_ERROR;
    databaseType database;

  /* sqlOpenSqlServer */
    logFunction(printf("sqlOpenSqlServer(\"%s\", ",
                       striAsUnquotedCStri(host));
                printf(FMT_D ", \"%s\", ",
                       port, striAsUnquotedCStri(dbName));
                printf("\"%s\", *)\n", striAsUnquotedCStri(user)););
    if (!findDll()) {
      logError(printf("sqlOpenSqlServer: findDll() failed\n"););
      err_info = DATABASE_ERROR;
      database = NULL;
    } else if (unlikely(port < 0 || port > 65535)) {
      err_info = RANGE_ERROR;
      database = NULL;
    } else {
      connectData.port = port;
      connectData.server = getQuotedSqlWStri(host, &connectData.serverLength, &err_info);
      if (unlikely(connectData.server == NULL)) {
        database = NULL;
      } else {
        connectData.database = getQuotedSqlWStri(dbName, &connectData.databaseLength, &err_info);
        if (unlikely(connectData.database == NULL)) {
          database = NULL;
        } else {
          connectData.uid = getQuotedSqlWStri(user, &connectData.uidLength, &err_info);
          if (unlikely(connectData.uid == NULL)) {
            database = NULL;
          } else {
            connectData.pwd = getQuotedSqlWStri(password, &connectData.pwdLength, &err_info);
            if (unlikely(connectData.pwd == NULL)) {
              database = NULL;
            } else {
              if (unlikely(!createConnectionString(&connectData, &err_info))) {
                database = NULL;
              } else {
                database = doOpenSqlServer(&connectData, &err_info);
                UNALLOC_SQLWSTRI(connectData.connectionString, connectData.connectionStringLength);
              } /* if */
              UNALLOC_SQLWSTRI(connectData.pwd, connectData.pwdLength);
            } /* if */
            UNALLOC_SQLWSTRI(connectData.uid, connectData.uidLength);
          } /* if */
          UNALLOC_SQLWSTRI(connectData.database, connectData.databaseLength);
        } /* if */
        UNALLOC_SQLWSTRI(connectData.server, connectData.serverLength);
      } /* if */
    } /* if */
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("sqlOpenSqlServer --> " FMT_U_MEM "\n",
                       (memSizeType) database););
    return database;
  } /* sqlOpenSqlServer */

#else



databaseType sqlOpenSqlServer (const const_striType host, intType port,
    const const_striType dbName, const const_striType user,
    const const_striType password)

  { /* sqlOpenSqlServer */
    logError(printf("sqlOpenSqlServer(\"%s\", ",
                    striAsUnquotedCStri(host));
             printf(FMT_D ", \"%s\", ",
                    port, striAsUnquotedCStri(dbName));
             printf("\"%s\", *): MS SQL-Server driver not present.\n",
                    striAsUnquotedCStri(user)););
    raise_error(RANGE_ERROR);
    return NULL;
  } /* sqlOpenSqlServer */

#endif
