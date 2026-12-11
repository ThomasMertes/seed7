/********************************************************************/
/*                                                                  */
/*  sql_odbc.c    Database access functions for the ODBC interface. */
/*  Copyright (C) 2014, 2015, 2017 - 2019, 2022  Thomas Mertes      */
/*  Copyright (C) 2024 - 2026  Thomas Mertes                        */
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
/*  File: seed7/src/sql_odbc.c                                      */
/*  Changes: 2014, 2015, 2017 - 2019, 2022  Thomas Mertes           */
/*           2024 - 2026  Thomas Mertes                             */
/*  Content: Database access functions for the ODBC interface.      */
/*                                                                  */
/********************************************************************/

#define LOG_FUNCTIONS 0
#define VERBOSE_EXCEPTIONS 0

#define LOG_CLI_FUNCTIONS 0

#include "version.h"

#define SIZEOF_SQLWCHAR ODBC_SIZEOF_SQLWCHAR

#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "wchar.h"
#include "time.h"
#include "limits.h"
#ifdef ODBC_INCLUDE
#if ODBC_INCLUDE_WINDOWS_H
#include "windows.h"
#endif
#include ODBC_INCLUDE
#if ODBC_INCLUDE_SQLEXT_H
#include "sqlext.h"
#endif
#endif

#include "common.h"
#include "data_rtl.h"
#include "striutl.h"
#include "heaputl.h"
#include "numutl.h"
#include "str_rtl.h"
#include "bst_rtl.h"
#include "int_rtl.h"
#include "tim_rtl.h"
#include "cmd_rtl.h"
#include "big_drv.h"
#include "rtl_err.h"
#include "dll_drv.h"
#include "sql_base.h"
#include "sql_drv.h"

#ifdef ODBC_INCLUDE

#ifdef ODBC_DLL
#define CLI_DLL ODBC_DLL
#endif

#define loadBaseDlls()
#define ODBC_DRIVER_FUNCTIONS_NEEDED
#define INTERVAL_FRACTION_PRECISION 6

#include "sql_cli.c"

typedef struct {
    const_striType driver;
    const_striType server;
    SQLWCHAR *driverW;
    memSizeType driverW_length;
    SQLWCHAR *serverW;
    memSizeType serverW_length;
    SQLWCHAR *dbNameW;
    memSizeType dbNameW_length;
    SQLWCHAR *userW;
    memSizeType userW_length;
    SQLWCHAR *passwordW;
    memSizeType passwordW_length;
  } connectDataRecord, *connectDataType;



static SQLWCHAR *quoteSqlWStri (const SQLWCHAR *wstri,
    memSizeType wstriLength, memSizeType *quotedLength)

  {
    striType stri;
    errInfoType err_info = OKAY_NO_ERROR;
    SQLWCHAR *quotedSqlWStri;

  /* quoteSqlWStri */
    stri = sqlwstri_to_stri(wstri, wstriLength, &err_info);
    if (unlikely(stri == NULL)) {
      quotedSqlWStri = NULL;
    } else {
      quotedSqlWStri = getQuotedSqlWStri(stri, quotedLength, &err_info);
      FREE_STRI(stri);
    } /* if */
    return quotedSqlWStri;
  } /* quoteSqlWStri */



static SQLWCHAR *getRegularName (SQLWCHAR *wstri, memSizeType wstriLength)

  {
    SQLWCHAR *destWstri;
    SQLWCHAR *regularName;

  /* getRegularName */
    if (likely(ALLOC_SQLWSTRI(regularName, wstriLength))) {
      destWstri = regularName;
      while (*wstri != '\0') {
        if (*wstri >= 'A' && *wstri <= 'Z') {
          *destWstri = (SQLWCHAR) (*wstri - 'A' + 'a');
          destWstri++;
        } else if (*wstri != ' ') {
          *destWstri = *wstri;
          destWstri++;
        } /* if */
        wstri++;
      } /* while */
      *destWstri = '\0';
    } /* if */
    return regularName;
  } /* getRegularName */



static SQLWCHAR *getRegularNameFromStri (const_striType stri,
    memSizeType *wstriLength)

  {
    SQLWCHAR *wstri;
    errInfoType err_info = OKAY_NO_ERROR;
    SQLWCHAR *compressedWstri;

  /* getRegularNameFromStri */
    wstri = stri_to_sqlwstri(stri, wstriLength, &err_info);
    if (unlikely(wstri == NULL)) {
      compressedWstri = NULL;
    } else {
      compressedWstri = getRegularName(wstri, *wstriLength);
      UNALLOC_SQLWSTRI(wstri, *wstriLength);
    } /* if */
    return compressedWstri;
  } /* getRegularNameFromStri */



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
    SQLHDBC sql_connection, const SQLWCHAR *driver, memSizeType driverLength,
    const SQLWCHAR *server, memSizeType serverLength)

  {
    const SQLWCHAR driverKey[] = {'D', 'R', 'I', 'V', 'E', 'R', '=', '\0'};
    const SQLWCHAR serverKey[] = {'S', 'E', 'R', 'V', 'E', 'R', '=', '\0'};
    const SQLWCHAR databaseKey[] = {'D', 'A', 'T', 'A', 'B', 'A', 'S', 'E', '=', '\0'};
    const SQLWCHAR uidKey[] = {'U', 'I', 'D', '=', '\0'};
    const SQLWCHAR pwdKey[] = {'P', 'W', 'D', '=', '\0'};
    memSizeType connectionStringLength;
    SQLWCHAR *inConnectionString;
    memSizeType stringLength;
    SQLWCHAR outConnectionString[4096];
    SQLSMALLINT outConnectionStringLength;
    SQLRETURN returnCode;
    boolType okay = TRUE;

  /* connectToServer */
    logFunction(printf("connectToServer(*, " FMT_U_MEM ", \"%s\", " FMT_U_MEM,
                       (memSizeType) sql_connection,
                       sqlwstriAsUnquotedCStri(driver), driverLength);
                printf(", \"%s\", " FMT_U_MEM ")\n",
                       sqlwstriAsUnquotedCStri(server), serverLength););
    if (unlikely(driverLength > SHRT_MAX ||
                 serverLength > SHRT_MAX ||
                 connectData->dbNameW_length > SHRT_MAX ||
                 connectData->userW_length > SHRT_MAX ||
                 connectData->passwordW_length > SHRT_MAX)) {
      okay = FALSE;
    } else {
      connectionStringLength = STRLEN(driverKey) + driverLength +
                               1 + STRLEN(serverKey) + serverLength;
      if (connectData->dbNameW_length != 0) {
        connectionStringLength += 1 + STRLEN(databaseKey) + connectData->dbNameW_length;
      } /* if */
      if (connectData->userW_length != 0) {
        connectionStringLength += 1 + STRLEN(uidKey) + connectData->userW_length;
      } /* if */
      if (connectData->passwordW_length != 0) {
        connectionStringLength += 1 + STRLEN(pwdKey) + connectData->passwordW_length;
      } /* if */
      if (unlikely(connectionStringLength > SHRT_MAX ||
                   !ALLOC_SQLWSTRI(inConnectionString, connectionStringLength))) {
        okay = FALSE;
      } else {
        memcpy(inConnectionString, driverKey, STRLEN(driverKey) * sizeof(SQLWCHAR));
        stringLength = STRLEN(driverKey);
        memcpy(&inConnectionString[stringLength], driver, driverLength * sizeof(SQLWCHAR));
        stringLength += driverLength;
        inConnectionString[stringLength] = ';';
        stringLength++;
        memcpy(&inConnectionString[stringLength], serverKey, STRLEN(serverKey) * sizeof(SQLWCHAR));
        stringLength += STRLEN(serverKey);
        memcpy(&inConnectionString[stringLength], server, serverLength * sizeof(SQLWCHAR));
        stringLength += serverLength;
        if (connectData->dbNameW_length != 0) {
          inConnectionString[stringLength] = ';';
          stringLength++;
          memcpy(&inConnectionString[stringLength], databaseKey, STRLEN(databaseKey) * sizeof(SQLWCHAR));
          stringLength += STRLEN(databaseKey);
          memcpy(&inConnectionString[stringLength], connectData->dbNameW, connectData->dbNameW_length * sizeof(SQLWCHAR));
          stringLength += connectData->dbNameW_length;
        } /* if */
        if (connectData->userW_length != 0) {
          inConnectionString[stringLength] = ';';
          stringLength++;
          memcpy(&inConnectionString[stringLength], uidKey, STRLEN(uidKey) * sizeof(SQLWCHAR));
          stringLength += STRLEN(uidKey);
          memcpy(&inConnectionString[stringLength], connectData->userW, connectData->userW_length * sizeof(SQLWCHAR));
          stringLength += connectData->userW_length;
        } /* if */
        if (connectData->passwordW_length != 0) {
          inConnectionString[stringLength] = ';';
          stringLength++;
          memcpy(&inConnectionString[stringLength], pwdKey, STRLEN(pwdKey) * sizeof(SQLWCHAR));
          stringLength += STRLEN(pwdKey);
          memcpy(&inConnectionString[stringLength], connectData->passwordW, connectData->passwordW_length * sizeof(SQLWCHAR));
          stringLength += connectData->passwordW_length;
        } /* if */
        inConnectionString[stringLength] = '\0';
        logMessage(printf("inConnectionString: %s\n",
                          sqlwstriAsUnquotedCStri(inConnectionString)););
        outConnectionString[0] = '\0';
        logMessage(printf("connectToServer: SQLDriverConnectW(" FMT_U_MEM
                          ", NULL, " FMT_U_MEM ", " FMT_U_MEM ", " FMT_U_MEM
                          ", " FMT_U_MEM ", %d, SQL_DRIVER_NOPROMPT)\n",
                          (memSizeType) sql_connection,
                          (memSizeType) inConnectionString,
                          stringLength,
                          (memSizeType) outConnectionString,
                          sizeof(outConnectionString) / sizeof(SQLWCHAR),
                          (int) outConnectionStringLength););
        returnCode = SQLDriverConnectW(sql_connection,
                                       NULL, /* GetDesktopWindow(), */
                                       (SQLWCHAR *) inConnectionString,
                                       (SQLSMALLINT) stringLength,
                                       outConnectionString,
                                       sizeof(outConnectionString) / sizeof(SQLWCHAR),
                                       &outConnectionStringLength,
                                       SQL_DRIVER_NOPROMPT);
        logMessage(printf("returnCode: %d\n", returnCode);
                   printf("outConnectionString: %s\n",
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



static boolType checkForServer (connectDataType connectData,
    SQLHDBC sql_connection, const SQLWCHAR *driver, memSizeType driverLength,
    SQLWCHAR *serverName, memSizeType serverNameLength,
    SQLWCHAR *regularNameOfSearchedServer)

  {
    SQLWCHAR *regularServerName;
    SQLWCHAR *quotedServer;
    memSizeType quotedServerLength;
    boolType okay = TRUE;

  /* checkForServer */
    logMessage(printf("check for server: %s\n",
                      sqlwstriAsUnquotedCStri(serverName)););
    regularServerName = getRegularName(serverName, serverNameLength);
    if (regularServerName != NULL) {
      if (wstriSearch(regularServerName, regularNameOfSearchedServer) != NULL) {
        logMessage(printf("server that matches requested one: %s\n",
                          sqlwstriAsUnquotedCStri(serverName)););
        quotedServer = quoteSqlWStri(serverName, serverNameLength,
                                     &quotedServerLength);
        if (quotedServer != NULL) {
          okay = connectToServer(connectData, sql_connection,
                                 driver, driverLength,
                                 quotedServer, quotedServerLength);
          UNALLOC_SQLWSTRI(quotedServer, quotedServerLength);
        } /* if */
      } /* if */
      UNALLOC_SQLWSTRI(regularServerName, serverNameLength);
    } /* if */
    return okay;
  } /* checkForServer */



static boolType searchForServer (connectDataType connectData,
    SQLHDBC sql_connection, SQLWCHAR *outConnectionString,
    const SQLWCHAR *driver, memSizeType driverLength,
    SQLWCHAR *regularNameOfSearchedServer)

  {
    const SQLWCHAR serverKey[] = {'S', 'E', 'R', 'V', 'E', 'R', '\0'};
    const SQLWCHAR *posFound;
    const SQLWCHAR *server;
    memSizeType serverNameLength;
    SQLWCHAR *serverName;
    boolType endName;
    boolType lastServer;
    memSizeType destPos;
    boolType okay = TRUE;

  /* searchForServer */
    logFunction(printf("searchForServer(*, *, \"%s\", ",
                       sqlwstriAsUnquotedCStri(outConnectionString));
                printf("\"%s\", " FMT_U_MEM ", ",
                       sqlwstriAsUnquotedCStri(driver));
                printf("\"%s\")\n",
                       sqlwstriAsUnquotedCStri(regularNameOfSearchedServer)););
    posFound = wstriSearch(outConnectionString, serverKey);
    if (posFound == NULL) {
      okay = FALSE;
    } else {
      posFound += STRLEN(serverKey);
      while (*posFound != '=' && *posFound != '\0') {
        posFound++;
      } /* while */
      if (*posFound != '=') {
        okay = FALSE;
      } else {
        posFound++;
        if (*posFound == '{') {
          posFound++;
          do {
            server = posFound;
            serverNameLength = 0;
            endName = FALSE;
            do {
              if (*posFound == ',' || *posFound == '\0') {
                endName = TRUE;
              } else if (*posFound == '}') {
                if (posFound[1] == '}') {
                  posFound += 2;
                  serverNameLength++;
                } else {
                  endName = TRUE;
                } /* if */
              } else {
                posFound++;
                serverNameLength++;
              } /* if */
            } while (!endName);
            lastServer = *posFound != ',';
            if (server != posFound) {
              if (ALLOC_SQLWSTRI(serverName, serverNameLength)) {
                for (destPos = 0; destPos < serverNameLength; destPos++) {
                  serverName[destPos] = *server;
                  if (*server == '}') {
                    server++;
                  } /* if */
                  server++;
                } /* for */
                serverName[serverNameLength] = '\0';
                okay = checkForServer(connectData, sql_connection,
                                      driver, driverLength,
                                      serverName, serverNameLength,
                                      regularNameOfSearchedServer);
                UNALLOC_SQLWSTRI(serverName, serverNameLength);
              } /* if */
            } /* if */
          } while (!okay && !lastServer);
        } else {
          server = posFound;
          while (*posFound != ';' && *posFound != '\0') {
            posFound++;
          } /* while */
          if (server != posFound) {
            serverNameLength = (memSizeType) (posFound - server);
            if (ALLOC_SQLWSTRI(serverName, serverNameLength)) {
              memcpy(serverName, server, serverNameLength * sizeof(SQLWCHAR));
              serverName[serverNameLength] = '\0';
              okay = checkForServer(connectData, sql_connection,
                                    driver, driverLength,
                                    serverName, serverNameLength,
                                    regularNameOfSearchedServer);
              UNALLOC_SQLWSTRI(serverName, serverNameLength);
            } /* if */
          } /* if */
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("searchForServer --> %d\n", okay););
    return okay;
  } /* searchForServer */



static boolType connectToDriver (connectDataType connectData,
    SQLHDBC sql_connection, const SQLWCHAR *driver, memSizeType driverLength)

  {
    const SQLWCHAR driverKey[] = {'D', 'R', 'I', 'V', 'E', 'R', '=', '\0'};
    memSizeType connectionStringLength;
    SQLWCHAR *inConnectionString;
    memSizeType stringLength;
    SQLWCHAR outConnectionString[4096];
    SQLSMALLINT outConnectionStringLength;
    SQLWCHAR *regularNameOfSearchedServer;
    memSizeType regularNameOfSearchedServerLength;
    SQLRETURN returnCode;
    boolType okay = TRUE;

  /* connectToDriver */
    logFunction(printf("connectToDriver(*, " FMT_U_MEM ", \"%s\", " FMT_U_MEM ")\n",
                       (memSizeType) sql_connection,
                       sqlwstriAsUnquotedCStri(driver),
                       driverLength););
    regularNameOfSearchedServer = getRegularNameFromStri(connectData->server,
        &regularNameOfSearchedServerLength);
    if (regularNameOfSearchedServer != NULL) {
      logMessage(printf("Searching for server: %s\n",
                        sqlwstriAsUnquotedCStri(regularNameOfSearchedServer)););
      if (unlikely(driverLength > SHRT_MAX)) {
        okay = FALSE;
      } else {
        connectionStringLength = STRLEN(driverKey) + driverLength;
        if (unlikely(connectionStringLength > SHRT_MAX ||
                     !ALLOC_SQLWSTRI(inConnectionString, connectionStringLength))) {
          okay = FALSE;
        } else {
          memcpy(inConnectionString, driverKey, STRLEN(driverKey) * sizeof(SQLWCHAR));
          stringLength = STRLEN(driverKey);
          memcpy(&inConnectionString[stringLength], driver, driverLength * sizeof(SQLWCHAR));
          stringLength += driverLength;
          inConnectionString[stringLength] = '\0';
          logMessage(printf("inConnectionString: %s\n",
                            sqlwstriAsUnquotedCStri(inConnectionString)););
          outConnectionString[0] = '\0';
          returnCode = SQLBrowseConnectW(sql_connection,
                                         (SQLWCHAR *) inConnectionString,
                                         (SQLSMALLINT) stringLength,
                                         outConnectionString,
                                         sizeof(outConnectionString) / sizeof(SQLWCHAR),
                                         &outConnectionStringLength);
          logMessage(printf("returnCode: %d\n", returnCode);
                     printf("outConnectionString: %s\n",
                            sqlwstriAsUnquotedCStri(outConnectionString)););
          if (returnCode != SQL_SUCCESS &&
              returnCode != SQL_SUCCESS_WITH_INFO &&
              returnCode != SQL_NEED_DATA) {
            okay = FALSE;
          } else {
            SQLDisconnect(sql_connection);
            okay = searchForServer(connectData, sql_connection, outConnectionString,
                                   driver, driverLength, regularNameOfSearchedServer);
          } /* if */
          UNALLOC_SQLWSTRI(inConnectionString, connectionStringLength);
        } /* if */
      } /* if */
      UNALLOC_SQLWSTRI(regularNameOfSearchedServer, regularNameOfSearchedServerLength);
    } /* if */
    if (!okay) {
      okay = connectToServer(connectData, sql_connection, driver,
                             driverLength, connectData->serverW,
                             connectData->serverW_length);
    } /* if */
    logFunction(printf("connectToDriver --> %d\n", okay););
    return okay;
  } /* connectToDriver */



static boolType driverConnect (connectDataType connectData, SQLHDBC sql_connection,
    SQLHENV sql_environment)

  {
    SQLWCHAR driver[4096];
    SQLWCHAR attr[4096];
    SQLWCHAR *regularNameOfSearchedDriver;
    memSizeType regularNameOfSearchedDriverLength;
    SQLWCHAR *regularDriverName;
    SQLSMALLINT driverLength;
    SQLWCHAR *quotedDriver;
    memSizeType quotedDriverLength;
    SQLSMALLINT attrLength;
    SQLUSMALLINT direction;
    boolType okay = FALSE;

  /* driverConnect */
    logFunction(printf("driverConnect\n"););
    if (connectData->driverW_length != 0) {
      regularNameOfSearchedDriver = getRegularNameFromStri(connectData->driver,
          &regularNameOfSearchedDriverLength);
      if (regularNameOfSearchedDriver != NULL) {
        logMessage(printf("Searching for driver: %s\n",
                          sqlwstriAsUnquotedCStri(regularNameOfSearchedDriver)););
        direction = SQL_FETCH_FIRST;
        while (!okay &&
               SQLDriversW(sql_environment, direction, driver,
                           sizeof(driver) / sizeof(SQLWCHAR), &driverLength,
                           attr, sizeof(attr) / sizeof(SQLWCHAR),
                           &attrLength) == SQL_SUCCESS) {
          direction = SQL_FETCH_NEXT;
          regularDriverName = getRegularName(driver, (memSizeType) driverLength);
          if (regularDriverName != NULL) {
            if (wstriSearch(regularDriverName, regularNameOfSearchedDriver) != NULL) {
              logMessage(printf("driver that matches requested one: %s\n",
                                sqlwstriAsUnquotedCStri(driver)););
              quotedDriver = quoteSqlWStri(driver,
                                           (memSizeType) driverLength,
                                           &quotedDriverLength);
              if (quotedDriver != NULL) {
                okay = connectToDriver(connectData, sql_connection, quotedDriver,
                                       quotedDriverLength);
                UNALLOC_SQLWSTRI(quotedDriver, quotedDriverLength);
              } /* if */
            } /* if */
            UNALLOC_SQLWSTRI(regularDriverName, (memSizeType) driverLength);
          } /* if */
        } /* while */
        UNALLOC_SQLWSTRI(regularNameOfSearchedDriver, regularNameOfSearchedDriverLength);
      } /* if */
    } /* if */
    logFunction(printf("driverConnect --> %d\n", okay););
    return okay;
  } /* driverConnect */



#if ANY_LOG_ACTIVE
static void listDrivers (connectDataType connectData, SQLHDBC sql_connection,
    SQLHENV sql_environment)

  {
    SQLWCHAR driver[4096];
    SQLWCHAR attr[4096];
    SQLSMALLINT driverLength;
    SQLSMALLINT attrLength;
    SQLUSMALLINT direction;
    SQLWCHAR *attrPtr;

  /* listDrivers */
    printf("Available odbc drivers:\n");
    direction = SQL_FETCH_FIRST;
    memset(driver, 0, sizeof(driver));
    memset(attr, 0, sizeof(attr));
    while (SQLDriversW(sql_environment, direction,
                       driver, sizeof(driver) / sizeof(SQLWCHAR), &driverLength,
                       attr, sizeof(attr) / sizeof(SQLWCHAR), &attrLength) == SQL_SUCCESS) {
      direction = SQL_FETCH_NEXT;
      printf("%s\n", sqlwstriAsUnquotedCStri(driver));
      attrPtr = attr;
      while (*attrPtr != '\0') {
        printf("  %s\n", sqlwstriAsUnquotedCStri(attrPtr));
        while (*attrPtr != '\0') {
          attrPtr++;
        } /* while */
        attrPtr++;
      } /* while */
      /* peekDriver(connectData, sql_connection, driver, driverLength); */
    } /* while */
    printf("--- end of list ---\n");
  } /* listDrivers */



static void listDataSources (SQLHENV sql_environment)

  {
    SQLCHAR dsn[4096];
    SQLCHAR desc[4096];
    SQLSMALLINT dsn_ret;
    SQLSMALLINT desc_ret;
    SQLUSMALLINT direction;

  /* listDataSources */
    printf("List of data sources:\n");
    direction = SQL_FETCH_FIRST;
    while (SQLDataSources(sql_environment, direction,
                          dsn, sizeof(dsn), &dsn_ret,
                          desc, sizeof(desc), &desc_ret) == SQL_SUCCESS) {
      direction = SQL_FETCH_NEXT;
      printf("%s - %s\n", dsn, desc);
    } /* while */
    printf("--- end of list ---\n");
  } /* listDataSources */
#endif



databaseType sqlOpenOdbc (const const_striType driver,
    const const_striType server, const const_striType dbName,
    const const_striType user, const const_striType password)

  {
    connectDataRecord connectData;
    SQLHENV sql_environment = NULL;
    SQLHDBC sql_connection = NULL;
    SQLRETURN returnCode;
    errInfoType err_info = OKAY_NO_ERROR;
    databaseType database;

  /* sqlOpenOdbc */
    logFunction(printf("sqlOpenOdbc(\"%s\", ",
                       striAsUnquotedCStri(driver));
                printf("\"%s\", ", striAsUnquotedCStri(server));
                printf("\"%s\", ", striAsUnquotedCStri(dbName));
                printf("\"%s\", *)\n", striAsUnquotedCStri(user)););
    if (!findDll()) {
      logError(printf("sqlOpenOdbc: findDll() failed\n"););
      err_info = DATABASE_ERROR;
      database = NULL;
    } else if (unlikely((connectData.driverW = getQuotedSqlWStri(driver,
                             &connectData.driverW_length, &err_info)) == NULL)) {
      database = NULL;
    } else {
      connectData.serverW = getQuotedSqlWStri(server, &connectData.serverW_length, &err_info);
      if (unlikely(connectData.serverW == NULL)) {
        database = NULL;
      } else {
        connectData.dbNameW = getQuotedSqlWStri(dbName, &connectData.dbNameW_length, &err_info);
        if (unlikely(connectData.dbNameW == NULL)) {
          database = NULL;
        } else {
          connectData.userW = getQuotedSqlWStri(user, &connectData.userW_length, &err_info);
          if (unlikely(connectData.userW == NULL)) {
            database = NULL;
          } else {
            connectData.passwordW = getQuotedSqlWStri(password, &connectData.passwordW_length, &err_info);
            if (unlikely(connectData.passwordW == NULL)) {
              database = NULL;
            } else {
              /* printf("dbName:   %ls\n", connectData.dbNameW);
                 printf("user:     %ls\n", connectData.userW);
                 printf("password: *\n"); */
              if (unlikely(connectData.dbNameW_length   > SHRT_MAX ||
                           connectData.userW_length     > SHRT_MAX ||
                           connectData.passwordW_length > SHRT_MAX)) {
                err_info = RANGE_ERROR;
                database = NULL;
              } else {
                connectData.driver = driver;
                connectData.server = server;
                err_info = prepareSqlConnection(&sql_environment, &sql_connection);
                if (unlikely(err_info != OKAY_NO_ERROR)) {
                  database = NULL;
                } else {
                  if (connectData.driverW_length == 0 &&
                      connectData.serverW_length == 0) {
                    returnCode = doSqlConnectW(sql_connection,
                                               dbName, user, password,
                                               &err_info);
                    if (err_info == OKAY_NO_ERROR &&
                        returnCode != SQL_SUCCESS &&
                        returnCode != SQL_SUCCESS_WITH_INFO) {
                      setDbErrorMsg("sqlOpenOdbc", "SQLConnectW",
                                    SQL_HANDLE_DBC, sql_connection);
                      logError(printf("sqlOpenOdbc: SQLConnectW(" FMT_U_MEM
                                      ", \"%s\", " FMT_U_MEM,
                                      (memSizeType) sql_connection,
                                      striAsUnquotedCStri(dbName),
                                      dbName->size);
                               printf(", \"%s\", " FMT_U_MEM ", *, *):\n"
                                      "returnCode: " FMT_D16 "\n%s\n",
                                      striAsUnquotedCStri(user),
                                      user->size,
                                      returnCode, dbError.message););
                    } /* if */
                  } else {
                    returnCode = SQL_ERROR;
                  } /* if */
                  if (unlikely(err_info != OKAY_NO_ERROR)) {
                    SQLFreeHandle(SQL_HANDLE_DBC, sql_connection);
                    SQLFreeHandle(SQL_HANDLE_ENV, sql_environment);
                    database = NULL;
                  } else {
                    if ((returnCode != SQL_SUCCESS &&
                         returnCode != SQL_SUCCESS_WITH_INFO) &&
                        !driverConnect(&connectData, sql_connection, sql_environment)) {
                      if (connectData.driverW_length != 0 ||
                          connectData.serverW_length != 0) {
                        setDbErrorMsg("sqlOpenOdbc", "SQLConnect",
                                      SQL_HANDLE_DBC, sql_connection);
                        logError(printf("sqlOpenOdbc: SQLConnect:\n%s\n",
                                        dbError.message);
                                 listDrivers(&connectData, sql_connection, sql_environment);
                                 listDataSources(sql_environment););
                      } /* if */
                      err_info = DATABASE_ERROR;
                      SQLFreeHandle(SQL_HANDLE_DBC, sql_connection);
                      SQLFreeHandle(SQL_HANDLE_ENV, sql_environment);
                      database = NULL;
                    } else {
                      database = createDbRecord(sql_environment, sql_connection, DB_CATEGORY_ODBC, &err_info);
                    } /* if */
                  } /* if */
                } /* if */
              } /* if */
              UNALLOC_SQLWSTRI(connectData.passwordW, connectData.passwordW_length);
            } /* if */
            UNALLOC_SQLWSTRI(connectData.userW, connectData.userW_length);
          } /* if */
          UNALLOC_SQLWSTRI(connectData.dbNameW, connectData.dbNameW_length);
        } /* if */
        UNALLOC_SQLWSTRI(connectData.serverW, connectData.serverW_length);
      } /* if */
      UNALLOC_SQLWSTRI(connectData.driverW, connectData.driverW_length);
    } /* if */
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("sqlOpenOdbc --> " FMT_U_MEM "\n",
                       (memSizeType) database););
    return database;
  } /* sqlOpenOdbc */

#else



databaseType sqlOpenOdbc (const const_striType driver,
    const const_striType server, const const_striType dbName,
    const const_striType user, const const_striType password)

  { /* sqlOpenOdbc */
    logError(printf("sqlOpenOdbc(\"%s\", ",
                    striAsUnquotedCStri(driver));
             printf("\"%s\", ", striAsUnquotedCStri(server));
             printf("\"%s\", ", striAsUnquotedCStri(dbName));
             printf("\"%s\", *): ODBC driver not present.\n",
                    striAsUnquotedCStri(user)););
    raise_error(RANGE_ERROR);
    return NULL;
  } /* sqlOpenOdbc */

#endif
