/********************************************************************/
/*                                                                  */
/*  cmd_unx.c     Command functions which call the Unix API.        */
/*  Copyright (C) 1989 - 2016, 2018 - 2021  Thomas Mertes           */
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
/*  File: seed7/src/cmd_unx.c                                       */
/*  Changes: 2010 - 2016, 2018 - 2021  Thomas Mertes                */
/*  Content: Command functions which call the Unix API.             */
/*                                                                  */
/********************************************************************/

#define LOG_FUNCTIONS 0
#define VERBOSE_EXCEPTIONS 0

#include "version.h"

/* #define _XOPEN_SOURCE 500 */
#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "time.h"
#include "limits.h"
#include "sys/types.h"
#include "sys/stat.h"
#include "sys/time.h"
#include "fcntl.h"
#include "signal.h"
#ifdef EMULATE_NODE_ENVIRONMENT
#include "emscripten.h"
#endif
#include "errno.h"

#if UNISTD_H_PRESENT
#include "unistd.h"
#endif

#if HAS_GETGRGID_R || HAS_GETGRGID || HAS_GETGRNAM_R || HAS_GETGRNAM
#include "grp.h"
#endif

#if HAS_GETPWUID_R || HAS_GETPWUID || HAS_GETPWNAM_R || HAS_GETPWNAM
#include "pwd.h"
#endif

#include "common.h"
#include "data_rtl.h"
#include "os_decls.h"
#include "heaputl.h"
#include "striutl.h"
#include "arr_rtl.h"
#include "cmd_rtl.h"
#include "tim_rtl.h"
#include "str_rtl.h"
#include "int_rtl.h"
#include "hsh_rtl.h"
#include "tim_drv.h"
#include "rtl_err.h"

#undef EXTERN
#define EXTERN
#include "cmd_drv.h"


#define CACHE_GID_TO_NAME 1
#define CACHE_UID_TO_NAME 1
#define CACHE_NAME_TO_GID 1
#define CACHE_NAME_TO_UID 1


#if CACHE_GID_TO_NAME || CACHE_UID_TO_NAME
typedef struct {
    intType timestamp;
    striType name;
  } nameCacheEntryRecord, *nameCacheEntryType;
#endif
#if CACHE_NAME_TO_GID || CACHE_NAME_TO_UID
typedef struct {
    intType timestamp;
    genericType id;
  } idCacheEntryRecord, *idCacheEntryType;
#endif

#if HAS_GETGRGID_R || HAS_GETGRGID || HAS_GETPWUID_R || HAS_GETPWUID
#if CACHE_GID_TO_NAME
static rtlHashType groupCache = NULL;
#endif
#if CACHE_UID_TO_NAME
static rtlHashType userCache = NULL;
#endif
#if CACHE_NAME_TO_GID
static rtlHashType gidCache = NULL;
#endif
#if CACHE_NAME_TO_UID
static rtlHashType uidCache = NULL;
#endif
#endif

rtlValueUnion strCreateValue (const rtlValueUnion source);
void strDestrValue (const rtlValueUnion old_value);
intType strCmpValue (const rtlValueUnion value1, const rtlValueUnion value2);

#if DO_HEAP_STATISTIC
size_t sizeof_nameCacheEntryRecord = 0;
size_t sizeof_idCacheEntryRecord = 0;
#endif

#ifndef PATH_MAX
#define PATH_MAX 2048
#endif

#if GID_T_SIZE == 32
#define FMT_GID        FMT_U32
#elif GID_T_SIZE == 64
#define FMT_GID        FMT_U64
#endif

#if UID_T_SIZE == 32
#define FMT_UID        FMT_U32
#elif UID_T_SIZE == 64
#define FMT_UID        FMT_U64
#endif

#ifdef EMULATE_ENVIRONMENT
char **environ7 = NULL;

#ifndef DETERMINE_OS_PROPERTIES_AT_RUNTIME
#define environmentStrncmp strncmp
#endif
#endif



/**
 *  Get the absolute path of the executable of the current process.
 *  @param arg_0 Parameter argv[0] from the function main() as string.
 *  @return the absolute path of the current process.
 */
striType getExecutablePath (const const_striType arg_0)

  {
#if HAS_SYMBOLIC_LINKS
    striType procSelfExe;
#ifdef APPEND_EXTENSION_TO_EXECUTABLE_PATH
    striType exeExtension;
#endif
#endif
    striType cwd;
    errInfoType err_info = OKAY_NO_ERROR;
    striType executablePath = NULL;

  /* getExecutablePath */
    logFunction(printf("getExecutablePath(\"%s\")\n", striAsUnquotedCStri(arg_0)););
#if HAS_SYMBOLIC_LINKS
    procSelfExe = CSTRI_LITERAL_TO_STRI("/proc/self/exe");
    if (likely(procSelfExe != NULL)) {
      executablePath = doReadLink(procSelfExe, &err_info);
      FREE_STRI(procSelfExe);
      if (executablePath != NULL) {
#ifdef APPEND_EXTENSION_TO_EXECUTABLE_PATH
        exeExtension = CSTRI_LITERAL_TO_STRI(EXECUTABLE_FILE_EXTENSION);
        if (likely(exeExtension != NULL)) {
          strAppendTemp(&executablePath, exeExtension);
        } else {
          FREE_STRI(executablePath);
          executablePath = NULL;
        } /* if */
#endif
      } /* if */
    } /* if */
    if (executablePath == NULL) {
      err_info = OKAY_NO_ERROR;
#endif
      /* All calls of getExecutablePath() assure that arg_0 is never NULL. */
      if (strChPos(arg_0, (charType) '/') == 0) {
        executablePath = examineSearchPath(arg_0);
      } else if (arg_0->size >= 1 && arg_0->mem[0] == (charType) '/') {
        executablePath = straightenAbsolutePath(arg_0);
      } else {
        cwd = doGetCwd(&err_info);
        if (unlikely(cwd == NULL)) {
          raise_error(err_info);
        } else {
          executablePath = concatPath(cwd, arg_0);
          FREE_STRI(cwd);
        } /* if */
      } /* if */
      if (likely(err_info == OKAY_NO_ERROR)) {
        if (unlikely(executablePath == NULL)) {
          raise_error(MEMORY_ERROR);
#if HAS_SYMBOLIC_LINKS
        } else {
          executablePath = followLink(executablePath, &err_info);
          if (unlikely(executablePath == NULL)) {
            raise_error(err_info);
          } /* if */
#endif
        } /* if */
      } /* if */
#if HAS_SYMBOLIC_LINKS
    } /* if */
#endif
    logFunction(printf("getExecutablePath --> \"%s\"\n",
                       striAsUnquotedCStri(executablePath)););
    return executablePath;
  } /* getExecutablePath */



#ifdef EMULATE_ENVIRONMENT
char *getenv7 (const char *name)

  {
    size_t nameLen;
    char **p;
    char *c;

  /* getenv7 */
    logFunction(printf("getenv7(%s\"%s\")\n",
                       name == NULL ? "NULL " : "",
                       name != NULL ? name : ""););
    if (name != NULL && environ7 != NULL && strchr(name, '=') == NULL) {
      nameLen = strlen(name);
      for (p = environ7; (c = *p) != NULL; ++p) {
        if (environmentStrncmp(c, name, nameLen) == 0 &&
            c[nameLen] == '=') {
          logFunction(printf("getenv7(\"%s\") --> \"%s\"\n",
                             name, &c[nameLen + 1]));
          return &c[nameLen + 1];
        } /* if */
      } /* for */
    } /* if */
    logFunction(printf("getenv7(%s\"%s\") --> NULL\n",
                       name == NULL ? "NULL " : "",
                       name != NULL ? name : ""););
    return NULL;
  } /* getenv7 */



int setenv7 (const char *name, const char *value, int overwrite)

  {
    size_t nameLen;
    size_t valueLen;
    char **p;
    char *c;
    size_t nameCount = 0;
    char **resizedEnviron7;

  /* setenv7 */
    logFunction(printf("setenv7(%s\"%s\", %s\"%s\", %d)\n",
                       name == NULL ? "NULL " : "",
                       name != NULL ? name : "",
                       value == NULL ? "NULL " : "",
                       value != NULL ? value : "",
                       overwrite););
    if (name == NULL || name[0] == '\0' ||
        strchr(name, '=') != NULL || value == NULL) {
      errno = EINVAL;
      return -1;
    } else {
      nameLen = strlen(name);
      valueLen = strlen(value);
      if (nameLen > MAX_MEMSIZETYPE - valueLen - 2) {
        errno = ENOMEM;
        return -1;
      } /* if */
      if (environ7 != NULL) {
        for (p = environ7; (c = *p) != NULL; ++p) {
          nameCount++;
          if (environmentStrncmp(c, name, nameLen) == 0 &&
              c[nameLen] == '=') {
            if (overwrite) {
              if ((c = realloc(*p, nameLen + valueLen + 2)) == NULL) {
                errno = ENOMEM;
                return -1;
              } else {
                *p = c;
                memcpy(&c[nameLen + 1], value, valueLen + 1);
              } /* if */
            } /* if **/
            return 0;
          } /* if */
        } /* for */
      } /* if */
      if (nameCount > MAX_MEMSIZETYPE / sizeof(char *) - 2) {
        errno = ENOMEM;
        return -1;
      } /* if */
      resizedEnviron7 = realloc(environ7, (nameCount + 2) * sizeof(char *));
      if (resizedEnviron7 == NULL) {
        errno = ENOMEM;
        return -1;
      } else {
        environ7 = resizedEnviron7;
        if ((c = malloc(nameLen + valueLen + 2)) == NULL) {
          errno = ENOMEM;
          return -1;
        } else {
          memcpy(c, name, nameLen);
          c[nameLen] = '=';
          memcpy(&c[nameLen + 1], value, valueLen + 1);
          environ7[nameCount] = c;
          environ7[nameCount + 1] = NULL;
          return 0;
        } /* if */
      } /* if */
    } /* if */
  } /* setenv7 */



int unsetenv7 (const char *name)

  {
    size_t nameLen;
    char **p;
    char *c;
    char **found = NULL;
    size_t nameCount = 0;
    char **resizedEnviron7;

  /* unsetenv7 */
    if (name == NULL || name[0] == '\0' || strchr(name, '=') != NULL) {
      errno = EINVAL;
      return -1;
    } else {
      nameLen = strlen(name);
      if (environ7 != NULL) {
        for (p = environ7; (c = *p) != NULL; ++p) {
          nameCount++;
          if (found == NULL && environmentStrncmp(c, name, nameLen) == 0 &&
              c[nameLen] == '=') {
            found = p;
          } /* if */
        } /* for */
        if (found != NULL) {
          free(*found);
          if (found != &environ7[nameCount - 1]) {
            *found = environ7[nameCount - 1];
          } /* if */
          environ7[nameCount - 1] = NULL;
          /* The realloc() below shrinks environ7. No need to     */
          /* check: nameCount <= MAX_MEMSIZETYPE / sizeof(char *) */
          resizedEnviron7 = realloc(environ7, nameCount * sizeof(char *));
          if (resizedEnviron7 != NULL) {
            environ7 = resizedEnviron7;
          } /* if */
        } /* if */
      } /* if */
      return 0;
    } /* if */
  } /* unsetenv7 */



#ifdef EMULATE_NODE_ENVIRONMENT
int setenvForNodeJs (const char *name, const char *value, int overwrite)

  {
    int result;

  /* setenvForNodeJs */
    result = setenv7(name, value, overwrite);
    if (result == 0) {
      EM_ASM({
        let key = Module.UTF8ToString($0);
        let value = Module.UTF8ToString($1);
        let overwrite = $2;
        if (typeof process !== "undefined") {
          if (key in process.env) {
            if (overwrite) {
              process.env[key] = value;
            }
          } else {
            process.env[key] = value;
          }
        }
      }, name, value, overwrite);
    } /* if */
    return result;
  } /* setenvForNodeJs */



int unsetenvForNodeJs (const char *name)

  {
    int result;

  /* unsetenvForNodeJs */
    result = unsetenv7(name);
    if (result == 0) {
      EM_ASM({
        let key = Module.UTF8ToString($0);
        if (typeof process !== "undefined") {
          delete process.env[key];
        }
      }, name);
    } /* if */
    return result;
  } /* unsetenvForNodeJs */
#endif
#endif


#if HAS_GETGRGID_R || HAS_GETGRGID || HAS_GETPWUID_R || HAS_GETPWUID
#if CACHE_GID_TO_NAME || CACHE_UID_TO_NAME
static void destrNameCacheEntry (rtlValueUnion cacheValue)

  {
    nameCacheEntryType cacheEntry;

  /* destrNameCacheEntry */
    cacheEntry = (nameCacheEntryType) cacheValue.ptrValue;
    FREE_STRI(cacheEntry->name);
    FREE_RECORD(cacheEntry, nameCacheEntryRecord, count.name_cache);
  } /* destrNameCacheEntry */



static striType getCachedNameFromId (rtlHashType nameCache, genericType id)

  {
    rtlValueUnion idKey;
    rtlValueUnion defaultData;
    rtlValueUnion cacheValue;
    nameCacheEntryType cacheEntry;
    striType name;

  /* getCachedNameFromId */
    idKey.genericValue = id;
    defaultData.ptrValue = NULL;
    if (nameCache != NULL &&
        (cacheValue = hshIdxWithDefault(nameCache, idKey,
                                        defaultData, (intType) id,
                                        (compareFuncType) &valueCmp),
                                        cacheValue.ptrValue != NULL)) {
      cacheEntry = (nameCacheEntryType) cacheValue.ptrValue;
      if (cacheEntry->timestamp + 10000000 < timMicroSec()) {
        hshExcl(nameCache, idKey, (intType) id,
                (compareFuncType) &valueCmp,
                (destrFuncType) &valueDestr,
                (destrFuncType) &destrNameCacheEntry);
        name = NULL;
      } else if (likely(ALLOC_STRI_SIZE_OK(name,
                                           cacheEntry->name->size))) {
        /* If this allocation fails, name is NULL. */
        /* A name of NULL signals a cache miss.    */
        /* There is no danger to get double        */
        /* entries, since hashAdd() fails if the   */
        /* key is already in the hash map.         */
        name->size = cacheEntry->name->size;
        memcpy(name->mem, cacheEntry->name->mem,
               cacheEntry->name->size * sizeof(strElemType));
      } /* if */
    } else {
      name = NULL;
    } /* if */
    logFunction(printf("getCachedNameFromId(" FMT_X_MEM ", "
                       FMT_U_GEN ") --> \"%s\"\n",
                       (memSizeType) nameCache, id,
                       striAsUnquotedCStri(name)););
    return name;
  } /* getCachedNameFromId */



static rtlHashType addNameToCache (rtlHashType nameCache, genericType id, striType name)

  {
    nameCacheEntryType cacheEntry;
    rtlValueUnion idKey;
    rtlValueUnion data;

  /* addNameToCache */
    logFunction(printf("addNameToCache(" FMT_X_MEM ", "
                       FMT_U_GEN ", \"%s\")\n",
                       (memSizeType) nameCache, id,
                       striAsUnquotedCStri(name)););
    if (nameCache == NULL) {
      logMessage(printf("addNameToCache: New hash table.\n"););
      nameCache = hshEmpty();
#if DO_HEAP_STATISTIC
      sizeof_nameCacheEntryRecord = sizeof(nameCacheEntryRecord);
#endif
    } /* if */
    if (likely(nameCache != NULL)) {
      if (likely(ALLOC_RECORD(cacheEntry, nameCacheEntryRecord,
                              count.name_cache))) {
        if (likely(ALLOC_STRI_SIZE_OK(cacheEntry->name, name->size))) {
          cacheEntry->name->size = name->size;
          memcpy(cacheEntry->name->mem, name->mem,
                 name->size * sizeof(strElemType));
          cacheEntry->timestamp = timMicroSec();
          idKey.genericValue = id;
          data.ptrValue = (rtlPtrType) cacheEntry;
          if (unlikely(!hashAdd(nameCache, idKey, data,
                                (intType) id,
                                (compareFuncType) &valueCmp,
                                (createFuncType) &valueCreate,
                                (createFuncType) &ptrCreateValue))) {
            /* hashAdd() fails if there is not enough memory, */
            /* or if the key is already in the hash map.      */
            FREE_STRI(cacheEntry->name);
            FREE_RECORD(cacheEntry, nameCacheEntryRecord,
                        count.name_cache);
          } /* if */
        } else {
          FREE_RECORD(cacheEntry, nameCacheEntryRecord,
                      count.name_cache);
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("addNameToCache --> " FMT_X_MEM "\n",
                       (memSizeType) nameCache););
    return nameCache;
  } /* addNameToCache */
#endif



#if CACHE_NAME_TO_GID || CACHE_NAME_TO_UID
static void destrIdCacheEntry (rtlValueUnion cacheValue)

  {
    idCacheEntryType cacheEntry;

  /* destrIdCacheEntry */
    cacheEntry = (idCacheEntryType) cacheValue.ptrValue;
    FREE_RECORD(cacheEntry, idCacheEntryRecord, count.id_cache);
  } /* destrIdCacheEntry */



static genericType getCachedIdFromName (rtlHashType idCache,
    const const_striType name)

  {
    rtlValueUnion nameKey;
    rtlValueUnion defaultData;
    rtlValueUnion cacheValue;
    idCacheEntryType cacheEntry;
    genericType id;

  /* getCachedIdFromName */
    nameKey.striValue = (striType) name;
    defaultData.ptrValue = NULL;
    if (idCache != NULL &&
        (cacheValue = hshIdxWithDefault(idCache, nameKey,
                                        defaultData, stringHashCode(name),
                                        (compareFuncType) &strCmpValue),
                                        cacheValue.ptrValue != NULL)) {
      cacheEntry = (idCacheEntryType) cacheValue.ptrValue;
      if (cacheEntry->timestamp + 10000000 < timMicroSec()) {
        hshExcl(idCache, nameKey, stringHashCode(name),
                (compareFuncType) &strCmpValue,
                (destrFuncType) &strDestrValue,
                (destrFuncType) &destrIdCacheEntry);
        id = (genericType) -1;
      } else {
        id = cacheEntry->id;
      } /* if */
    } else {
      id = (genericType) -1;
    } /* if */
    logFunction(printf("getCachedIdFromName(" FMT_X_MEM ", "
                       "\"%s\") --> " FMT_U_GEN "\n",
                       (memSizeType) idCache,
                       striAsUnquotedCStri(name), id););
    return id;
  } /* getCachedIdFromName */



static rtlHashType addIdToCache (rtlHashType idCache,
    const const_striType name, genericType id)

  {
    idCacheEntryType cacheEntry;
    rtlValueUnion nameKey;
    rtlValueUnion data;

  /* addIdToCache */
    logFunction(printf("addIdToCache(" FMT_X_MEM ", \"%s\""
                       FMT_U_GEN ")\n",
                       (memSizeType) idCache,
                       striAsUnquotedCStri(name), id););
    if (idCache == NULL) {
      logMessage(printf("addIdToCache: New hash table.\n"););
      idCache = hshEmpty();
#if DO_HEAP_STATISTIC
      sizeof_idCacheEntryRecord = sizeof(idCacheEntryRecord);
#endif
    } /* if */
    if (likely(idCache != NULL)) {
      if (likely(ALLOC_RECORD(cacheEntry, idCacheEntryRecord,
                              count.id_cache))) {
        cacheEntry->id = id;
        cacheEntry->timestamp = timMicroSec();
        nameKey.striValue = (striType) name;
        data.ptrValue = (rtlPtrType) cacheEntry;
        if (unlikely(!hashAdd(idCache, nameKey, data,
                              stringHashCode(name),
                              (compareFuncType) &strCmpValue,
                              (createFuncType) &strCreateValue,
                              (createFuncType) &ptrCreateValue))) {
          /* hashAdd() fails if there is not enough memory, */
          /* or if the key is already in the hash map.      */
          FREE_RECORD(cacheEntry, idCacheEntryRecord,
                      count.id_cache);
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("addIdToCache --> " FMT_X_MEM "\n",
                       (memSizeType) idCache););
    return idCache;
  } /* addIdToCache */
#endif
#endif



void freeNameCache (void)

  { /* freeNameCache */
#if HAS_GETGRGID_R || HAS_GETGRGID || HAS_GETPWUID_R || HAS_GETPWUID
#if CACHE_GID_TO_NAME
    hshDestr(groupCache, (destrFuncType) &valueDestr,
             (destrFuncType) &destrNameCacheEntry);
    groupCache = NULL;
#endif
#if CACHE_UID_TO_NAME
    hshDestr(userCache, (destrFuncType) &valueDestr,
             (destrFuncType) &destrNameCacheEntry);
    userCache = NULL;
#endif
#if CACHE_NAME_TO_GID
    hshDestr(gidCache, (destrFuncType) &strDestrValue,
             (destrFuncType) &destrIdCacheEntry);
    gidCache = NULL;
#endif
#if CACHE_NAME_TO_UID
    hshDestr(uidCache, (destrFuncType) &strDestrValue,
             (destrFuncType) &destrIdCacheEntry);
    uidCache = NULL;
#endif
#endif
  } /* freeNameCache */



#if HAS_GETGRGID_R || HAS_GETGRGID
static striType getGroupFromGid (gid_t gid, errInfoType *err_info)

  {
#if HAS_GETGRGID_R
    int getgrgid_result;
    struct group grp;
    char buffer[2048];
    char *largeBuffer = NULL;
    memSizeType bufferSize;
#endif
    struct group *grpResult;
    striType group;

  /* getGroupFromGid */
    logFunction(printf("getGroupFromGid(%s" FMT_GID ", %d)\n",
                       gid == (gid_t) -1 ? "-" : "",
                       gid == (gid_t) -1 ? (gid_t) 1 : gid,
                       *err_info););
#if CACHE_GID_TO_NAME
    group = getCachedNameFromId(groupCache, (genericType) gid);
    if (group == NULL) {
#endif
#if HAS_GETGRGID_R
      getgrgid_result = getgrgid_r(gid, &grp, buffer,
                                   sizeof(buffer), &grpResult);
      if (getgrgid_result == ERANGE) {
        bufferSize = 2 * sizeof(buffer);
        do {
          largeBuffer = malloc(bufferSize);
          if (unlikely(largeBuffer == NULL)) {
            *err_info = MEMORY_ERROR;
            group = NULL;
          } else {
            getgrgid_result = getgrgid_r(gid, &grp, largeBuffer,
                                         bufferSize, &grpResult);
            if (getgrgid_result == ERANGE) {
              free(largeBuffer);
              largeBuffer = NULL;
              if (unlikely(bufferSize > MAX_MEMSIZETYPE / 2)) {
                *err_info = MEMORY_ERROR;
                group = NULL;
              } else {
                bufferSize *= 2;
              } /* if */
            } /* if */
          } /* if */
        } while (getgrgid_result == ERANGE &&
                 *err_info == OKAY_NO_ERROR);
      } /* if */
      if (likely(*err_info == OKAY_NO_ERROR)) {
        if (unlikely(getgrgid_result != 0)) {
          logError(printf("getGroupFromGid: getgrgid_r(" FMT_GID ", ...) failed:\n"
                          "errno=%d\nerror: %s\n",
                          gid, getgrgid_result, strerror(getgrgid_result)););
          *err_info = FILE_ERROR;
          group = NULL;
        } else
#else
        grpResult = getgrgid(gid);
#endif
        {
          if (grpResult != NULL) {
            group = cstri8_or_cstri_to_stri(grpResult->gr_name);
          } else {
            group = intStr((intType) gid);
          } /* if */
          if (unlikely(group == NULL)) {
            *err_info = MEMORY_ERROR;
#if CACHE_GID_TO_NAME
          } else {
            groupCache = addNameToCache(groupCache, (genericType) gid, group);
#endif
          } /* if */
        }
#if HAS_GETGRGID_R
        if (largeBuffer != NULL) {
          free(largeBuffer);
        } /* if */
      } /* if */
#endif
#if CACHE_GID_TO_NAME
    } /* if */
#endif
    logFunction(printf("getGroupFromGid --> \"%s\" (err_info=%d)\n",
                       striAsUnquotedCStri(group), *err_info););
    return group;
  } /* getGroupFromGid */

#else



static striType getGroupFromGid (gid_t gid, errInfoType *err_info)

  {
    striType group;

  /* getGroupFromGid */
    logFunction(printf("getGroupFromGid(%s" FMT_GID ", %d)\n",
                       gid == (gid_t) -1 ? "-" : "",
                       gid == (gid_t) -1 ? (gid_t) 1 : gid,
                       *err_info););
    group = intStr((intType) gid);
    if (unlikely(group == NULL)) {
      *err_info = MEMORY_ERROR;
    } /* if */
    logFunction(printf("getGroupFromGid --> \"%s\" (err_info=%d)\n",
                       striAsUnquotedCStri(group), *err_info););
    return group;
  } /* getGroupFromGid */

#endif



#if HAS_GETGRNAM_R || HAS_GETGRNAM
static gid_t getGidFromGroup (const const_striType group, errInfoType *err_info)

  {
    os_striType os_group;
#if HAS_GETGRNAM_R
    int getgrnam_result;
    struct group grp;
    char buffer[2048];
    char *largeBuffer = NULL;
    memSizeType bufferSize;
#endif
    struct group *grpResult;
    unsigned long gidNum;
    char *endptr;
    gid_t gid;

  /* getGidFromGroup */
    logFunction(printf("getGidFromGroup(\"%s\", %d)\n",
                       striAsUnquotedCStri(group), *err_info););
#if CACHE_NAME_TO_GID
    gid = (gid_t) getCachedIdFromName(gidCache, group);
    if (gid == (gid_t) -1) {
#endif
      os_group = stri_to_os_stri(group, err_info);
      if (unlikely(os_group == NULL)) {
        logError(printf("getGidFromGroup: stri_to_os_stri(\"%s\", *, *) failed:\n"
                        "err_info=%d\n",
                        striAsUnquotedCStri(group), *err_info););
        gid = (gid_t) -1;
      } else {
#if HAS_GETGRNAM_R
        getgrnam_result = getgrnam_r(os_group, &grp, buffer,
                                     sizeof(buffer), &grpResult);
        if (getgrnam_result == ERANGE) {
          bufferSize = 2 * sizeof(buffer);
          do {
            largeBuffer = malloc(bufferSize);
            if (unlikely(largeBuffer == NULL)) {
              *err_info = MEMORY_ERROR;
              gid = (gid_t) -1;
            } else {
              getgrnam_result = getgrnam_r(os_group, &grp, largeBuffer,
                                           bufferSize, &grpResult);
              if (getgrnam_result == ERANGE) {
                free(largeBuffer);
                largeBuffer = NULL;
                if (unlikely(bufferSize > MAX_MEMSIZETYPE / 2)) {
                  *err_info = MEMORY_ERROR;
                  gid = (gid_t) -1;
                } else {
                  bufferSize *= 2;
                } /* if */
              } /* if */
            } /* if */
          } while (getgrnam_result == ERANGE &&
                   *err_info == OKAY_NO_ERROR);
        } /* if */
        if (likely(*err_info == OKAY_NO_ERROR)) {
          if (unlikely(getgrnam_result != 0)) {
            logError(printf("getGidFromGroup: getgrnam_r(\"%s\", ...) failed:\n"
                            "errno=%d\nerror: %s\n",
                            os_group, getgrnam_result, strerror(getgrnam_result)););
            *err_info = FILE_ERROR;
            gid = (gid_t) -1;
          } else
#elif HAS_GETGRNAM
          grpResult = getgrnam(os_group);
#endif
          if (grpResult != NULL) {
            gid = grpResult->gr_gid;
#if CACHE_NAME_TO_GID
            if (gid != (gid_t) -1) {
              gidCache = addIdToCache(gidCache, group, (genericType) gid);
            } /* if */
#endif
          } else if (os_group[0] >= '0' && os_group[0] <= '9') {
            gidNum = strtoul(os_group, &endptr, 10);
            if (gidNum != ULONG_MAX && endptr[0] == '\0' &&
                (gid_t) gidNum == gidNum && (gid_t) gidNum != (gid_t) -1) {
              gid = (gid_t) gidNum;
            } else {
              *err_info = RANGE_ERROR;
              gid = (gid_t) -1;
            } /* if */
          } else {
            *err_info = RANGE_ERROR;
            gid = (gid_t) -1;
          } /* if */
#if HAS_GETGRNAM_R
          if (largeBuffer != NULL) {
            free(largeBuffer);
          } /* if */
        } /* if */
#endif
        os_stri_free(os_group);
      } /* if */
#if CACHE_NAME_TO_GID
    } /* if */
#endif
    logFunction(printf("getGidFromGroup --> %s" FMT_GID " (err_info=%d)\n",
                       gid == (gid_t) -1 ? "-" : "",
                       gid == (gid_t) -1 ? (gid_t) 1 : gid,
                       *err_info););
    return gid;
  } /* getGidFromGroup */

#else



static gid_t getGidFromGroup (const const_striType group, errInfoType *err_info)

  {
    os_striType os_group;
    unsigned long gidNum;
    char *endptr;
    gid_t gid;

  /* getGidFromGroup */
    logFunction(printf("getGidFromGroup(\"%s\", %d)\n",
                       striAsUnquotedCStri(group), *err_info););
    os_group = stri_to_os_stri(group, err_info);
    if (unlikely(os_group == NULL)) {
      logError(printf("getGidFromGroup: stri_to_os_stri(\"%s\", *, *) failed:\n"
                      "err_info=%d\n",
                      striAsUnquotedCStri(group), *err_info););
      gid = (gid_t) -1;
    } else {
      if (os_group[0] >= '0' && os_group[0] <= '9') {
        gidNum = strtoul(os_group, &endptr, 10);
        if (gidNum != ULONG_MAX && endptr[0] == '\0' &&
            (gid_t) gidNum == gidNum && (gid_t) gidNum != (gid_t) -1) {
          gid = (gid_t) gidNum;
        } else {
          *err_info = RANGE_ERROR;
          gid = (gid_t) -1;
        } /* if */
      } else {
        *err_info = RANGE_ERROR;
        gid = (gid_t) -1;
      } /* if */
      os_stri_free(os_group);
    } /* if */
    logFunction(printf("getGidFromGroup --> %s" FMT_GID " (err_info=%d)\n",
                       gid == (gid_t) -1 ? "-" : "",
                       gid == (gid_t) -1 ? (gid_t) 1 : gid,
                       *err_info););
    return gid;
  } /* getGidFromGroup */

#endif



#if HAS_GETPWUID_R || HAS_GETPWUID
static striType getUserFromUid (uid_t uid, errInfoType *err_info)

  {
#if HAS_GETPWUID_R
    int getpwuid_result;
    struct passwd pwd;
    char buffer[2048];
    char *largeBuffer = NULL;
    memSizeType bufferSize;
#endif
    struct passwd *pwdResult;
    striType user;

  /* getUserFromUid */
    logFunction(printf("getUserFromUid(%s" FMT_UID ", %d)\n",
                       uid == (uid_t) -1 ? "-" : "",
                       uid == (uid_t) -1 ? (uid_t) 1 : uid,
                       *err_info););
#if CACHE_UID_TO_NAME
    user = getCachedNameFromId(userCache, (genericType) uid);
    if (user == NULL) {
#endif
#if HAS_GETPWUID_R
      getpwuid_result = getpwuid_r(uid, &pwd, buffer,
                                   sizeof(buffer), &pwdResult);
      if (getpwuid_result == ERANGE) {
        bufferSize = 2 * sizeof(buffer);
        do {
          largeBuffer = malloc(bufferSize);
          if (unlikely(largeBuffer == NULL)) {
            *err_info = MEMORY_ERROR;
            user = NULL;
          } else {
            getpwuid_result = getpwuid_r(uid, &pwd, largeBuffer,
                                         bufferSize, &pwdResult);
            if (getpwuid_result == ERANGE) {
              free(largeBuffer);
              largeBuffer = NULL;
              if (unlikely(bufferSize > MAX_MEMSIZETYPE / 2)) {
                *err_info = MEMORY_ERROR;
                user = NULL;
              } else {
                bufferSize *= 2;
              } /* if */
            } /* if */
          } /* if */
        } while (getpwuid_result == ERANGE &&
                 *err_info == OKAY_NO_ERROR);
      } /* if */
      if (likely(*err_info == OKAY_NO_ERROR)) {
        if (unlikely(getpwuid_result != 0)) {
          logError(printf("getUserFromUid: getpwuid_r(" FMT_UID ", ...) failed:\n"
                          "errno=%d\nerror: %s\n",
                          uid, getpwuid_result, strerror(getpwuid_result)););
          *err_info = FILE_ERROR;
          user = NULL;
        } else
#else
        pwdResult = getpwuid(uid);
#endif
        {
          if (pwdResult != NULL) {
            user = cstri8_or_cstri_to_stri(pwdResult->pw_name);
          } else {
            user = intStr((intType) uid);
          } /* if */
          if (unlikely(user == NULL)) {
            *err_info = MEMORY_ERROR;
#if CACHE_UID_TO_NAME
          } else {
            userCache = addNameToCache(userCache, (genericType) uid, user);
#endif
          } /* if */
        }
#if HAS_GETPWUID_R
        if (largeBuffer != NULL) {
          free(largeBuffer);
        } /* if */
      } /* if */
#endif
#if CACHE_UID_TO_NAME
    } /* if */
#endif
    logFunction(printf("getUserFromUid --> \"%s\" (err_info=%d)\n",
                       striAsUnquotedCStri(user), *err_info););
    return user;
  } /* getUserFromUid */

#else



static striType getUserFromUid (uid_t uid, errInfoType *err_info)

  {
    striType user;

  /* getUserFromUid */
    logFunction(printf("getUserFromUid(%s" FMT_UID ", %d)\n",
                       uid == (uid_t) -1 ? "-" : "",
                       uid == (uid_t) -1 ? (uid_t) 1 : uid,
                       *err_info););
    user = intStr((intType) uid);
    if (unlikely(user == NULL)) {
      *err_info = MEMORY_ERROR;
    } /* if */
    logFunction(printf("getUserFromUid --> \"%s\" (err_info=%d)\n",
                       striAsUnquotedCStri(user), *err_info););
    return user;
  } /* getUserFromUid */

#endif



#if HAS_GETPWNAM_R || HAS_GETPWNAM
static uid_t getUidFromUser (const const_striType user, errInfoType *err_info)

  {
    os_striType os_user;
#if HAS_GETPWNAM_R
    int getpwnam_result;
    struct passwd pwd;
    char buffer[2048];
    char *largeBuffer = NULL;
    memSizeType bufferSize;
#endif
    struct passwd *pwdResult;
    unsigned long uidNum;
    char *endptr;
    uid_t uid;

  /* getUidFromUser */
    logFunction(printf("getUidFromUser(\"%s\", %d)\n",
                       striAsUnquotedCStri(user), *err_info););
#if CACHE_NAME_TO_UID
    uid = (uid_t) getCachedIdFromName(uidCache, user);
    if (uid == (uid_t) -1) {
#endif
      os_user = stri_to_os_stri(user, err_info);
      if (unlikely(os_user == NULL)) {
        logError(printf("getUidFromUser: stri_to_os_stri(\"%s\", *, *) failed:\n"
                        "err_info=%d\n",
                        striAsUnquotedCStri(user), *err_info););
        uid = (uid_t) -1;
      } else {
#if HAS_GETPWNAM_R
        getpwnam_result = getpwnam_r(os_user, &pwd, buffer,
                                     sizeof(buffer), &pwdResult);
        if (getpwnam_result == ERANGE) {
          bufferSize = 2 * sizeof(buffer);
          do {
            largeBuffer = malloc(bufferSize);
            if (unlikely(largeBuffer == NULL)) {
              *err_info = MEMORY_ERROR;
              uid = (uid_t) -1;
            } else {
              getpwnam_result = getpwnam_r(os_user, &pwd, largeBuffer,
                                           bufferSize, &pwdResult);
              if (getpwnam_result == ERANGE) {
                free(largeBuffer);
                largeBuffer = NULL;
                if (unlikely(bufferSize > MAX_MEMSIZETYPE / 2)) {
                  *err_info = MEMORY_ERROR;
                  uid = (uid_t) -1;
                } else {
                  bufferSize *= 2;
                } /* if */
              } /* if */
            } /* if */
          } while (getpwnam_result == ERANGE &&
                   *err_info == OKAY_NO_ERROR);
        } /* if */
        if (likely(*err_info == OKAY_NO_ERROR)) {
          if (unlikely(getpwnam_result != 0)) {
            logError(printf("getUidFromUser: getpwnam_r(\"%s\", ...) failed:\n"
                            "errno=%d\nerror: %s\n",
                            os_user, getpwnam_result, strerror(getpwnam_result)););
            *err_info = FILE_ERROR;
            uid = (uid_t) -1;
          } else
#elif HAS_GETPWNAM
          pwdResult = getpwnam(os_user);
#endif
          if (pwdResult != NULL) {
            uid = pwdResult->pw_uid;
#if CACHE_NAME_TO_UID
            if (uid != (uid_t) -1) {
              uidCache = addIdToCache(uidCache, user, (genericType) uid);
            } /* if */
#endif
          } else if (os_user[0] >= '0' && os_user[0] <= '9') {
            uidNum = strtoul(os_user, &endptr, 10);
            if (uidNum != ULONG_MAX && endptr[0] == '\0' &&
                (uid_t) uidNum == uidNum && (uid_t) uidNum != (uid_t) -1) {
              uid = (uid_t) uidNum;
            } else {
              *err_info = RANGE_ERROR;
              uid = (uid_t) -1;
            } /* if */
          } else {
            *err_info = RANGE_ERROR;
            uid = (uid_t) -1;
          } /* if */
#if HAS_GETPWNAM_R
          if (largeBuffer != NULL) {
            free(largeBuffer);
          } /* if */
        } /* if */
#endif
        os_stri_free(os_user);
      } /* if */
#if CACHE_NAME_TO_UID
    } /* if */
#endif
    logFunction(printf("getUidFromUser --> %s" FMT_UID " (err_info=%d)\n",
                       uid == (uid_t) -1 ? "-" : "",
                       uid == (uid_t) -1 ? (uid_t) 1 : uid,
                       *err_info););
    return uid;
  } /* getUidFromUser */

#else



static uid_t getUidFromUser (const const_striType user, errInfoType *err_info)

  {
    os_striType os_user;
    unsigned long uidNum;
    char *endptr;
    uid_t uid;

  /* getUidFromUser */
    logFunction(printf("getUidFromUser(\"%s\", %d)\n",
                       striAsUnquotedCStri(user), *err_info););
    os_user = stri_to_os_stri(user, err_info);
    if (unlikely(os_user == NULL)) {
      logError(printf("getUidFromUser: stri_to_os_stri(\"%s\", *, *) failed:\n"
                      "err_info=%d\n",
                      striAsUnquotedCStri(user), *err_info););
      uid = (uid_t) -1;
    } else {
      if (os_user[0] >= '0' && os_user[0] <= '9') {
        uidNum = strtoul(os_user, &endptr, 10);
        if (uidNum != ULONG_MAX && endptr[0] == '\0' &&
            (uid_t) uidNum == uidNum && (uid_t) uidNum != (uid_t) -1) {
          uid = (uid_t) uidNum;
        } else {
          *err_info = RANGE_ERROR;
          uid = (uid_t) -1;
        } /* if */
      } else {
        *err_info = RANGE_ERROR;
        uid = (uid_t) -1;
      } /* if */
      os_stri_free(os_user);
    } /* if */
    logFunction(printf("getUidFromUser --> %s" FMT_UID " (err_info=%d)\n",
                       uid == (uid_t) -1 ? "-" : "",
                       uid == (uid_t) -1 ? (uid_t) 1 : uid,
                       *err_info););
    return uid;
  } /* getUidFromUser */

#endif



/**
 *  Determine the name of the group (GID) to which a file belongs.
 *  The function follows symbolic links.
 *  @return the name of the file group.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or a system function returns an error.
 */
striType cmdGetGroup (const const_striType filePath)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    int stat_result;
    striType group;

  /* cmdGetGroup */
    logFunction(printf("cmdGetGroup(\"%s\")\n",
                       striAsUnquotedCStri(filePath)););
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdGetGroup: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      group = NULL;
    } else {
      stat_result = os_stat(os_path, &stat_buf);
      if (unlikely(stat_result != 0)) {
        logError(printf("cmdGetGroup: os_stat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
        group = NULL;
      } else {
        group = getGroupFromGid(stat_buf.st_gid, &err_info);
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(group == NULL)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdGetGroup --> \"%s\"\n",
                       striAsUnquotedCStri(group)););
    return group;
  } /* cmdGetGroup */



/**
 *  Determine the name of the group (GID) to which a symbolic link belongs.
 *  The function only works for symbolic links and does not follow the
 *  symbolic link.
 *  @return the name of the file group.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or it is not a symbolic link, or a system function
 *             returns an error.
 */
striType cmdGetGroupOfSymlink (const const_striType filePath)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    int stat_result;
    striType group;

  /* cmdGetGroupOfSymlink */
    logFunction(printf("cmdGetGroupOfSymlink(\"%s\")\n",
                       striAsUnquotedCStri(filePath)););
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdGetGroupOfSymlink: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      group = NULL;
    } else {
      stat_result = os_lstat(os_path, &stat_buf);
      if (unlikely(stat_result != 0)) {
        logError(printf("cmdGetGroupOfSymlink: os_lstat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
        group = NULL;
      } else if (unlikely(!S_ISLNK(stat_buf.st_mode))) {
        logError(printf("cmdGetGroupOfSymlink: "
                        "The file \"" FMT_S_OS "\" is not a symbolic link.\n",
                        os_path););
        err_info = FILE_ERROR;
        group = NULL;
      } else {
        group = getGroupFromGid(stat_buf.st_gid, &err_info);
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(group == NULL)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdGetGroupOfSymlink --> \"%s\"\n",
                       striAsUnquotedCStri(group)););
    return group;
  } /* cmdGetGroupOfSymlink */



/**
 *  Determine the name of the owner (UID) of a file.
 *  The function follows symbolic links.
 *  @return the name of the file owner.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or a system function returns an error.
 */
striType cmdGetOwner (const const_striType filePath)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    int stat_result;
    striType owner;

  /* cmdGetOwner */
    logFunction(printf("cmdGetOwner(\"%s\")\n",
                       striAsUnquotedCStri(filePath)););
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdGetOwner: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      owner = NULL;
    } else {
      stat_result = os_stat(os_path, &stat_buf);
      if (unlikely(stat_result != 0)) {
        logError(printf("cmdGetOwner: os_stat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
        owner = NULL;
      } else {
        owner = getUserFromUid(stat_buf.st_uid, &err_info);
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(owner == NULL)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdGetOwner --> \"%s\"\n",
                       striAsUnquotedCStri(owner)););
    return owner;
  } /* cmdGetOwner */



/**
 *  Determine the name of the owner (UID) of a symbolic link.
 *  The function only works for symbolic links and does not follow the
 *  symbolic link.
 *  @return the name of the file owner.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or it is not a symbolic link, or a system function
 *             returns an error.
 */
striType cmdGetOwnerOfSymlink (const const_striType filePath)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    int stat_result;
    striType owner;

  /* cmdGetOwnerOfSymlink */
    logFunction(printf("cmdGetOwnerOfSymlink(\"%s\")\n",
                       striAsUnquotedCStri(filePath)););
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdGetOwnerOfSymlink: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      owner = NULL;
    } else {
      stat_result = os_lstat(os_path, &stat_buf);
      if (unlikely(stat_result != 0)) {
        logError(printf("cmdGetOwnerOfSymlink: os_lstat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
        owner = NULL;
      } else if (unlikely(!S_ISLNK(stat_buf.st_mode))) {
        logError(printf("cmdGetOwnerOfSymlink: "
                        "The file \"" FMT_S_OS "\" is not a symbolic link.\n",
                        os_path););
        err_info = FILE_ERROR;
        owner = NULL;
      } else {
        owner = getUserFromUid(stat_buf.st_uid, &err_info);
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(owner == NULL)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdGetOwnerOfSymlink --> \"%s\"\n",
                       striAsUnquotedCStri(owner)););
    return owner;
  } /* cmdGetOwnerOfSymlink */



/**
 *  Set the group of a file.
 *  The function follows symbolic links.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or a system function returns an error.
 */
void cmdSetGroup (const const_striType filePath, const const_striType group)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    gid_t gid;

  /* cmdSetGroup */
    logFunction(printf("cmdSetGroup(\"%s\", ", striAsUnquotedCStri(filePath));
                printf("\"%s\")\n", striAsUnquotedCStri(group)));
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdSetGroup: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      raise_error(err_info);
    } else {
      gid = getGidFromGroup(group, &err_info);
      if (unlikely(gid == (gid_t) -1)) {
        os_stri_free(os_path);
        raise_error(err_info);
      } else {
        if (unlikely(os_chown(os_path, (uid_t) -1, gid) != 0)) {
          logError(printf("cmdSetGroup: chown(\"" FMT_S_OS "\", -1, "
                          FMT_GID ") failed:\n"
                          "errno=%d\nerror: %s\n",
                          os_path, gid, errno, strerror(errno)););
          os_stri_free(os_path);
          raise_error(FILE_ERROR);
        } else {
          os_stri_free(os_path);
        } /* if */
      } /* if */
    } /* if */
  } /* cmdSetGroup */



/**
 *  Set the group of a symbolic link.
 *  The function only works for symbolic links and does not follow the
 *  symbolic link.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or it is not a symbolic link, or a system function
 *             returns an error.
 */
void cmdSetGroupOfSymlink (const const_striType filePath, const const_striType group)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    gid_t gid;

  /* cmdSetGroupOfSymlink */
    logFunction(printf("cmdSetGroupOfSymlink(\"%s\", ", striAsUnquotedCStri(filePath));
                printf("\"%s\")\n", striAsUnquotedCStri(group)));
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdSetGroupOfSymlink: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
    } else {
      if (unlikely(os_lstat(os_path, &stat_buf) != 0)) {
        logError(printf("cmdSetGroupOfSymlink: os_lstat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
      } else if (unlikely(!S_ISLNK(stat_buf.st_mode))) {
        logError(printf("cmdSetGroupOfSymlink: "
                        "The file \"" FMT_S_OS "\" is not a symbolic link.\n",
                        os_path););
        err_info = FILE_ERROR;
      } else {
        gid = getGidFromGroup(group, &err_info);
        if (likely(gid != (gid_t) -1)) {
          if (unlikely(os_lchown(os_path, (uid_t) -1, gid) != 0)) {
            logError(printf("cmdSetGroupOfSymlink: chown(\"" FMT_S_OS
                            "\", -1, " FMT_GID ") failed:\n"
                            "errno=%d\nerror: %s\n",
                            os_path, gid, errno, strerror(errno)););
            err_info = FILE_ERROR;
          } /* if */
        } /* if */
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      raise_error(err_info);
    } /* if */
  } /* cmdSetGroupOfSymlink */



/**
 *  Set the modification time of a symbolic link.
 *  The function only works for symbolic links and does not follow the
 *  symbolic link.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception RANGE_ERROR The time is invalid or cannot be
 *             converted to the system time.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or it is not a symbolic link, or a system function
 *             returns an error.
 */
void cmdSetMTimeOfSymlink (const const_striType filePath,
    intType year, intType month, intType day, intType hour,
    intType min, intType sec, intType micro_sec, intType time_zone)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    timeStampType modificationTime;
    struct timeval time_val[2];

  /* cmdSetMTimeOfSymlink */
    logFunction(printf("cmdSetMTimeOfSymlink(\"%s\", " F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "." F_D(06) " " FMT_D ")\n",
                       striAsUnquotedCStri(filePath), year, month,
                       day, hour, min, sec, micro_sec, time_zone););
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdSetMTimeOfSymlink: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
    } else {
      if (unlikely(os_lstat(os_path, &stat_buf) != 0)) {
        logError(printf("cmdSetMTimeOfSymlink: os_lstat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
      } else if (unlikely(!S_ISLNK(stat_buf.st_mode))) {
        logError(printf("cmdSetMTimeOfSymlink: "
                        "The file \"" FMT_S_OS "\" is not a symbolic link.\n",
                        os_path););
        err_info = FILE_ERROR;
      } else {
        modificationTime = timToTimestamp(year, month, day, hour, min, sec,
                                          time_zone);
        /* printf("modificationTime=" FMT_D64 "\n", modificationTime); */
        if (unlikely(modificationTime == TIMESTAMPTYPE_MIN ||
                     modificationTime < LONG_MIN ||
                     modificationTime > LONG_MAX)) {
          logError(printf("cmdSetMTimeOfSymlink: timToTimestamp("
                          F_D(04) "-" F_D(02) "-" F_D(02) " " F_D(02) ":"
                          F_D(02) ":" F_D(02) "." F_D(06) " " FMT_D ") failed "
                          "or the result does not fit into a long.\n",
                          year, month, day, hour, min, sec,
                          micro_sec, time_zone););
          err_info = RANGE_ERROR;
        } else {
          time_val[0].tv_sec = stat_buf.st_atime;
          time_val[0].tv_usec = 0;
          time_val[1].tv_sec = (long) modificationTime;
          time_val[1].tv_usec = 0;
          /* printf("modtime=%ld\n", time_val[1].tv_sec); */
#ifdef HAS_LUTIMES
          if (unlikely(os_lutimes(os_path, time_val) != 0)) {
            logError(printf("cmdSetMTimeOfSymlink: "
                            "os_lutimes(\"" FMT_S_OS "\", [%ld, %ld]) failed.\n"
                            "errno=%d\nerror: %s\n",
                            os_path, time_val[0].tv_sec, time_val[1].tv_sec,
                            errno, strerror(errno)););
            err_info = FILE_ERROR;
          } /* if */
#else
          logError(printf("cmdSetMTimeOfSymlink: "
                          "The function lutimes() is not available.\n"););
          err_info = FILE_ERROR;
#endif
        } /* if */
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdSetMTimeOfSymlink -->\n"););
  } /* cmdSetMTimeOfSymlink */



/**
 *  Set the owner of a file.
 *  The function follows symbolic links.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or a system function returns an error.
 */
void cmdSetOwner (const const_striType filePath, const const_striType owner)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    uid_t uid;

  /* cmdSetOwner */
    logFunction(printf("cmdSetOwner(\"%s\", ", striAsUnquotedCStri(filePath));
                printf("\"%s\")\n", striAsUnquotedCStri(owner)));
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdSetOwner: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
      raise_error(err_info);
    } else {
      uid = getUidFromUser(owner, &err_info);
      if (unlikely(uid == (uid_t) -1)) {
        os_stri_free(os_path);
        raise_error(err_info);
      } else {
        if (unlikely(os_chown(os_path, uid, (gid_t) -1) != 0)) {
          logError(printf("cmdSetOwner: chown(\"" FMT_S_OS "\", "
                          FMT_UID ", -1) failed:\n"
                          "errno=%d\nerror: %s\n",
                          os_path, uid, errno, strerror(errno)););
          os_stri_free(os_path);
          raise_error(FILE_ERROR);
        } else {
          os_stri_free(os_path);
        } /* if */
      } /* if */
    } /* if */
  } /* cmdSetOwner */



/**
 *  Set the owner of a symbolic link.
 *  The function only works for symbolic links and does not follow the
 *  symbolic link.
 *  @exception MEMORY_ERROR Not enough memory to convert 'filePath'
 *             to the system path type.
 *  @exception RANGE_ERROR 'filePath' does not use the standard path
 *             representation or it cannot be converted to the system
 *             path type.
 *  @exception FILE_ERROR The file described with 'filePath' does not
 *             exist, or it is not a symbolic link, or a system function
 *             returns an error.
 */
void cmdSetOwnerOfSymlink (const const_striType filePath, const const_striType owner)

  {
    os_striType os_path;
    int path_info = PATH_IS_NORMAL;
    errInfoType err_info = OKAY_NO_ERROR;
    os_stat_struct stat_buf;
    uid_t uid;

  /* cmdSetOwnerOfSymlink */
    logFunction(printf("cmdSetOwnerOfSymlink(\"%s\", ", striAsUnquotedCStri(filePath));
                printf("\"%s\")\n", striAsUnquotedCStri(owner)));
    os_path = cp_to_os_path(filePath, &path_info, &err_info);
    if (unlikely(os_path == NULL)) {
      logError(printf("cmdSetOwnerOfSymlink: cp_to_os_path(\"%s\", *, *) failed:\n"
                      "path_info=%d, err_info=%d\n",
                      striAsUnquotedCStri(filePath), path_info, err_info););
    } else {
      if (unlikely(os_lstat(os_path, &stat_buf) != 0)) {
        logError(printf("cmdSetOwnerOfSymlink: os_lstat(\"" FMT_S_OS "\") failed:\n"
                        "errno=%d\nerror: %s\n",
                        os_path, errno, strerror(errno)););
        err_info = FILE_ERROR;
      } else if (unlikely(!S_ISLNK(stat_buf.st_mode))) {
        logError(printf("cmdSetOwnerOfSymlink: "
                        "The file \"" FMT_S_OS "\" is not a symbolic link.\n",
                        os_path););
        err_info = FILE_ERROR;
      } else {
        uid = getUidFromUser(owner, &err_info);
        if (likely(uid != (uid_t) -1)) {
          if (unlikely(os_lchown(os_path, uid, (gid_t) -1) != 0)) {
            logError(printf("cmdSetOwnerOfSymlink: chown(\"" FMT_S_OS
                            "\", " FMT_UID ", -1) failed:\n"
                            "errno=%d\nerror: %s\n",
                            os_path, uid, errno, strerror(errno)););
            err_info = FILE_ERROR;
          } /* if */
        } /* if */
      } /* if */
      os_stri_free(os_path);
    } /* if */
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      raise_error(err_info);
    } /* if */
  } /* cmdSetOwnerOfSymlink */



striType cmdUser (void)

  {
    errInfoType err_info = OKAY_NO_ERROR;
    striType user;

  /* cmdUser */
    user = getUserFromUid(getuid(), &err_info);
    if (unlikely(user == NULL)) {
      raise_error(err_info);
    } /* if */
    logFunction(printf("cmdUser() --> \"%s\"\n",
                       striAsUnquotedCStri(user)););
    return user;
  } /* cmdUser */
