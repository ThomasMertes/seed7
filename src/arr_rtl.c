/********************************************************************/
/*                                                                  */
/*  arr_rtl.c     Primitive actions for the array type.             */
/*  Copyright (C) 1989 - 2016, 2018, 2019  Thomas Mertes            */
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
/*  File: seed7/src/arr_rtl.c                                       */
/*  Changes: 1991 - 1994, 2005, 2006, 2013  Thomas Mertes           */
/*  Content: Primitive actions for the array type.                  */
/*                                                                  */
/*  The functions from this file should only be used in compiled    */
/*  Seed7 programs. The interpreter should not use functions of     */
/*  this file.                                                      */
/*                                                                  */
/*  The functions in this file use type declarations from the       */
/*  include file data_rtl.h instead of data.h. Therefore the types  */
/*  rtlArrayType and rtlObjectType are declared different from the  */
/*  types arrayType and objectType in the interpreter.              */
/*                                                                  */
/********************************************************************/

#define LOG_FUNCTIONS 0
#define VERBOSE_EXCEPTIONS 0

#include "version.h"

#include "stdlib.h"
#include "stdio.h"
#include "string.h"

#include "common.h"
#include "data_rtl.h"
#include "os_decls.h"
#include "heaputl.h"
#include "striutl.h"
#include "str_rtl.h"
#include "cmd_rtl.h"
#include "cmd_drv.h"
#include "rtl_err.h"

#undef EXTERN
#define EXTERN
#include "arr_rtl.h"


#define QSORT_LIMIT 8



#if ANY_LOG_ACTIVE
#ifdef USE_WMAIN
static void printArgv (const int argc, const utf16striType *const argv)
#else
static void printArgv (const int argc, const cstriType *const argv)
#endif

  {
    int pos;

  /* printArgv */
    if (argv == NULL) {
      printf("NULL");
    } else {
      printf("{");
      for (pos = 0; pos <= argc && argv[pos] != NULL; pos++) {
        if (pos != 0) {
          printf(", ");
        } /* if */
#ifdef USE_WMAIN
        printf("\"" FMT_S_OS "\"", argv[pos]);
#else
        printf("\"%s\"", argv[pos]);
#endif
      } /* for */
      printf("}");
    }
  } /* printArgv */
#endif



/**
 *  Sort an array of 'rtlObjectType' elements with the quicksort algorithm.
 *  In contrast to qsort() this function uses a different compare function.
 *  The compare function of qsort() has two void pointers as parameters.
 *  @param begin_sort Pointer to first element to be sorted.
 *  @param end_sort Pointer to the last element to be sorted.
 *  @param cmp_func Pointer to a compare function that gets two values as
 *         'rtlValueUnion' and compares them.
 */
static void rtl_qsort_array (rtlObjectType *begin_sort, rtlObjectType *end_sort,
    const compareFuncType cmp_func)

  {
    rtlValueUnion compare_elem;
    rtlValueUnion help_element;
    rtlObjectType *middle_elem;
    rtlObjectType *less_elem;
    rtlObjectType *greater_elem;
    intType cmp;

  /* rtl_qsort_array */
    if (end_sort - begin_sort < QSORT_LIMIT) {
      /* Use insertion sort */
      for (middle_elem = begin_sort + 1; middle_elem <= end_sort; middle_elem++) {
        compare_elem = middle_elem->value;
        less_elem = begin_sort - 1;
        do {
          less_elem++;
          cmp = cmp_func(less_elem->value, compare_elem);
        } while (cmp < 0 && less_elem != middle_elem);
        if (less_elem != middle_elem) {
          memmove(&less_elem[1], less_elem, (memSizeType)
                  (middle_elem - less_elem) * sizeof(rtlObjectType));
          less_elem->value = compare_elem;
        } /* if */
      } /* for */
    } else {
      middle_elem = &begin_sort[((memSizeType)(end_sort - begin_sort)) >> 1];
      compare_elem = middle_elem->value;
      middle_elem->value = end_sort->value;
      end_sort->value = compare_elem;
      less_elem = begin_sort - 1;
      greater_elem = end_sort;
      do {
        do {
          less_elem++;
          cmp = cmp_func(less_elem->value, compare_elem);
        } while (cmp < 0 && less_elem != end_sort);
        do {
          greater_elem--;
          cmp = cmp_func(greater_elem->value, compare_elem);
        } while (cmp > 0 && greater_elem != begin_sort);
        help_element = less_elem->value;
        less_elem->value = greater_elem->value;
        greater_elem->value = help_element;
      } while (greater_elem > less_elem);
      greater_elem->value = less_elem->value;
      less_elem->value = compare_elem;
      end_sort->value = help_element;
      rtl_qsort_array(begin_sort, less_elem - 1, cmp_func);
      rtl_qsort_array(less_elem + 1, end_sort, cmp_func);
    } /* if */
  } /* rtl_qsort_array */



/**
 *  Reverse sort an array of 'rtlObjectType' elements with the quicksort algorithm.
 *  In contrast to qsort() this function uses a different compare function.
 *  The compare function of qsort() has two void pointers as parameters.
 *  @param begin_sort Pointer to first element to be sorted.
 *  @param end_sort Pointer to the last element to be sorted.
 *  @param cmp_func Pointer to a compare function that gets two values as
 *         'rtlValueUnion' and compares them.
 */
static void rtl_qsort_array_reverse (rtlObjectType *begin_sort, rtlObjectType *end_sort,
    const compareFuncType cmp_func)

  {
    rtlValueUnion compare_elem;
    rtlValueUnion help_element;
    rtlObjectType *middle_elem;
    rtlObjectType *less_elem;
    rtlObjectType *greater_elem;
    intType cmp;

  /* rtl_qsort_array_reverse */
    if (end_sort - begin_sort < QSORT_LIMIT) {
      /* Use insertion sort */
      for (middle_elem = begin_sort + 1; middle_elem <= end_sort; middle_elem++) {
        compare_elem = middle_elem->value;
        greater_elem = begin_sort - 1;
        do {
          greater_elem++;
          cmp = cmp_func(greater_elem->value, compare_elem);
        } while (cmp > 0 && greater_elem != middle_elem);
        if (greater_elem != middle_elem) {
          memmove(&greater_elem[1], greater_elem, (memSizeType)
                  (middle_elem - greater_elem) * sizeof(rtlObjectType));
          greater_elem->value = compare_elem;
        } /* if */
      } /* for */
    } else {
      middle_elem = &begin_sort[((memSizeType)(end_sort - begin_sort)) >> 1];
      compare_elem = middle_elem->value;
      middle_elem->value = end_sort->value;
      end_sort->value = compare_elem;
      greater_elem = begin_sort - 1;
      less_elem = end_sort;
      do {
        do {
          greater_elem++;
          cmp = cmp_func(greater_elem->value, compare_elem);
        } while (cmp > 0 && greater_elem != end_sort);
        do {
          less_elem--;
          cmp = cmp_func(less_elem->value, compare_elem);
        } while (cmp < 0 && less_elem != begin_sort);
        help_element = greater_elem->value;
        greater_elem->value = less_elem->value;
        less_elem->value = help_element;
      } while (less_elem > greater_elem);
      less_elem->value = greater_elem->value;
      greater_elem->value = compare_elem;
      end_sort->value = help_element;
      rtl_qsort_array_reverse(begin_sort, greater_elem - 1, cmp_func);
      rtl_qsort_array_reverse(greater_elem + 1, end_sort, cmp_func);
    } /* if */
  } /* rtl_qsort_array_reverse */



void freeStringArray (rtlArrayType anArray)

  {
    memSizeType arraySize;
    memSizeType pos;

  /* freeStringArray */
    if (anArray != NULL) {
      arraySize = arraySize(anArray);
      for (pos = 0; pos < arraySize; pos++) {
        strDestr(anArray->arr[pos].value.striValue);
      } /* for */
      FREE_RTL_ARRAY(anArray, arraySize);
    } /* if */
  } /* freeStringArray */



/**
 *  Get the name of the program without path and extension.
 *  @param arg_0 Parameter argv[0] from the function main() as string.
 *  @return the name of the program.
 */
static striType getProgramName (const const_striType arg_0)

  {
    memSizeType name_len;
#if defined LINKED_PROGRAM_EXTENSION || defined EXECUTABLE_FILE_EXTENSION
    striType exeExtension;
#endif
    intType lastSlashPos;
    striType program_name;

  /* getProgramName */
    logFunction(printf("getProgramName(\"%s\")",
                       striAsUnquotedCStri(arg_0));
                fflush(stdout););
    name_len = arg_0->size;
#if defined LINKED_PROGRAM_EXTENSION || defined EXECUTABLE_FILE_EXTENSION
#ifdef LINKED_PROGRAM_EXTENSION
    exeExtension = CSTRI_LITERAL_TO_STRI(LINKED_PROGRAM_EXTENSION);
#else
    exeExtension = CSTRI_LITERAL_TO_STRI(EXECUTABLE_FILE_EXTENSION);
#endif
    if (name_len > exeExtension->size &&
        memcmp(&arg_0->mem[arg_0->size - exeExtension->size],
               exeExtension->mem, exeExtension->size * sizeof(strElemType)) == 0) {
      name_len -= exeExtension->size;
    } /* if */
    FREE_STRI(exeExtension);
#endif
    lastSlashPos = strRChPos(arg_0, (charType) '/');
    name_len -= (memSizeType) lastSlashPos;
    if (ALLOC_STRI_SIZE_OK(program_name, name_len)) {
      program_name->size = name_len;
      memcpy(program_name->mem, &arg_0->mem[lastSlashPos],
             name_len * sizeof(strElemType));
    } /* if */
    logFunctionResult(printf("\"%s\"\n", striAsUnquotedCStri(program_name)););
    return program_name;
  } /* getProgramName */



/**
 *  Copy the arguments from argv to an array of strings.
 *  @param argv Parameter from the function main().
 */
static rtlArrayType copyArgv (const int argc, const os_striType *const argv)

  {
    memSizeType arg_c;
    rtlArrayType arg_v;
    memSizeType number;
    errInfoType err_info = OKAY_NO_ERROR;
    striType stri;

  /* copyArgv */
    logFunction(printf("copyArgv(%d, ...)\n", argc););
    if (unlikely(argc < 0)) {
      logError(printf("copyArgv(%d, ...): Argc is negative.\n",
                      argc););
      raise_error(RANGE_ERROR);
      arg_v = NULL;
    } else {
      arg_c = (memSizeType) (argc);
      if (unlikely(!ALLOC_RTL_ARRAY(arg_v, arg_c))) {
        raise_error(MEMORY_ERROR);
      } else {
        arg_v->min_position = 1;
        arg_v->max_position = (intType) (arg_c);
        for (number = 0; number < arg_c; number++) {
          stri = os_stri_to_stri(argv[number], &err_info);
          if (likely(stri != NULL)) {
            arg_v->arr[number].value.striValue = stri;
          } else {
            logError(printf("copyArgv(%d, ...): "
                            "os_stri_to_stri(\"" FMT_S_OS "\", *) failed:\n"
                            "err_info=%d\n",
                            argc, argv[number], err_info););
            while (number >= 1) {
              number--;
              stri = arg_v->arr[number].value.striValue;
              FREE_STRI(stri);
            } /* while */
            FREE_RTL_ARRAY(arg_v, arg_c);
            raise_error(err_info);
            arg_v = NULL;
            number = arg_c; /* leave for-loop */
          } /* if */
        } /* for */
      } /* if */
    } /* if */
    logFunction(printf("copyArgv -->\n"););
    return arg_v;
  } /* copyArgv */



/**
 *  Get the Seed7 argument vector of a program.
 *  The name of the program is not part of the Seed7 argument vector.
 *  @param argc Parameter from the function main().
 *  @param argv Parameter from the function main().
 *  @param arg_0 NULL or address to which argv[0] is copied.
 *  @param programName NULL or address to which the program name
 *         (without path and extension) is copied.
 *  @param exePath NULL or address to which the absolute path of the
 *         executable is copied (symbolic links of the path are resolved).
 *  @return an array with the argument vector.
 */
#ifdef USE_WMAIN
rtlArrayType getArgv (const int argc, const utf16striType *const argv,
    striType *arg_0, striType *programName, striType *exePath)

  {
    errInfoType err_info = OKAY_NO_ERROR;
    striType arg_0_temp;
    rtlArrayType arg_v;

  /* getArgv */
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", %s", arg_0 != NULL ? "*" : "NULL");
                printf(", %s", programName != NULL ? "*" : "NULL");
                printf(", %s)\n", exePath != NULL ? "*" : "NULL"););
#if EMULATE_ROOT_CWD
    initEmulatedCwd(&err_info);
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      logError(printf("getArgv(%d, ...): initEmulatedCwd(*) failed:\n"
                      "err_info=%d\n",
                      argc, err_info););
      raise_error(err_info);
      arg_v = NULL;
    } else
#endif
    {
      arg_0_temp = cp_from_os_path(argv[0], &err_info);
      if (unlikely(arg_0_temp == NULL)) {
        logError(printf("getArgv(%d, ...): "
                        "cp_from_os_path(\"%ls\", *) failed:\n"
                        "err_info=%d\n",
                        argc, argv[0], err_info););
      } else {
        if (programName != NULL) {
          *programName = getProgramName(arg_0_temp);
          if (*programName == NULL) {
            err_info = MEMORY_ERROR;
          } /* if */
        } /* if */
        if (exePath != NULL) {
          *exePath = getExecutablePath(arg_0_temp);
          if (*exePath == NULL) {
            err_info = MEMORY_ERROR;
          } /* if */
        } /* if */
        if (arg_0 != NULL) {
          *arg_0 = arg_0_temp;
        } else {
          FREE_STRI(arg_0_temp);
        } /* if */
      } /* if */
      if (unlikely(err_info != OKAY_NO_ERROR)) {
        raise_error(err_info);
        arg_v = NULL;
      } else {
        arg_v = copyArgv(argc - 1, &argv[1]);
      } /* if */
    }
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", \"%s\"",
                       striAsUnquotedCStri(arg_0 != NULL ? *arg_0 : NULL));
                printf(", \"%s\"",
                       striAsUnquotedCStri(programName != NULL ? *programName : NULL));
                printf(", \"%s\") -->\n",
                       striAsUnquotedCStri(exePath != NULL ? *exePath : NULL)));
    return arg_v;
  } /* getArgv */

#elif defined OS_STRI_WCHAR



rtlArrayType getArgv (const int argc, const cstriType *const argv,
    striType *arg_0, striType *programName, striType *exePath)

  {
    int w_argc;
    os_striType *w_argv;
    errInfoType err_info = OKAY_NO_ERROR;
    striType arg_0_temp;
    rtlArrayType arg_v;

  /* getArgv */
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", %s", arg_0 != NULL ? "*" : "NULL");
                printf(", %s", programName != NULL ? "*" : "NULL");
                printf(", %s)\n", exePath != NULL ? "*" : "NULL"););
#if EMULATE_ROOT_CWD
    initEmulatedCwd(&err_info);
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      logError(printf("getArgv(%d, ...): initEmulatedCwd(*) failed:\n"
                      "err_info=%d\n",
                      argc, err_info););
      raise_error(err_info);
      arg_v = NULL;
    } else
#endif
    {
      w_argv = getUtf16Argv(&w_argc);
      if (unlikely(w_argv == NULL)) {
        raise_error(MEMORY_ERROR);
        arg_v = NULL;
      } else {
        arg_0_temp = cp_from_os_path(w_argv[0], &err_info);
        if (unlikely(arg_0_temp == NULL)) {
          logError(printf("getArgv(%d, ...): "
                          "cp_from_os_path(\"" FMT_S_OS "\", *) failed:\n"
                          "err_info=%d\n",
                          argc, w_argv[0], err_info););
        } else {
          if (programName != NULL) {
            *programName = getProgramName(arg_0_temp);
            if (*programName == NULL) {
              err_info = MEMORY_ERROR;
            } /* if */
          } /* if */
          if (exePath != NULL) {
            *exePath = getExecutablePath(arg_0_temp);
            if (*exePath == NULL) {
              err_info = MEMORY_ERROR;
            } /* if */
          } /* if */
          if (arg_0 != NULL) {
            *arg_0 = arg_0_temp;
          } else {
            FREE_STRI(arg_0_temp);
          } /* if */
        } /* if */
        if (unlikely(err_info != OKAY_NO_ERROR)) {
          raise_error(err_info);
          arg_v = NULL;
        } else {
          arg_v = copyArgv(w_argc - 1, &w_argv[1]);
        } /* if */
        freeUtf16Argv(w_argv);
      } /* if */
    }
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", \"%s\"",
                       striAsUnquotedCStri(arg_0 != NULL ? *arg_0 : NULL));
                printf(", \"%s\"",
                       striAsUnquotedCStri(programName != NULL ? *programName : NULL));
                printf(", \"%s\") -->\n",
                       striAsUnquotedCStri(exePath != NULL ? *exePath : NULL)));
    return arg_v;
  } /* getArgv */

#else



rtlArrayType getArgv (const int argc, const cstriType *const argv,
    striType *arg_0, striType *programName, striType *exePath)

  {
    errInfoType err_info = OKAY_NO_ERROR;
    striType arg_0_temp;
    rtlArrayType arg_v;

  /* getArgv */
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", %s", arg_0 != NULL ? "*" : "NULL");
                printf(", %s", programName != NULL ? "*" : "NULL");
                printf(", %s)\n", exePath != NULL ? "*" : "NULL"););
#if EMULATE_ROOT_CWD
    initEmulatedCwd(&err_info);
    if (unlikely(err_info != OKAY_NO_ERROR)) {
      logError(printf("getArgv(%d, ...): initEmulatedCwd(*) failed:\n"
                      "err_info=%d\n",
                      argc, err_info););
      raise_error(err_info);
      arg_v = NULL;
    } else
#endif
    {
      arg_0_temp = cp_from_os_path(argv[0], &err_info);
      if (unlikely(arg_0_temp == NULL)) {
        logError(printf("getArgv(%d, ...): "
                        "cp_from_os_path(\"%s\", *) failed:\n"
                        "err_info=%d\n",
                        argc, argv[0], err_info););
      } else {
        if (programName != NULL) {
          *programName = getProgramName(arg_0_temp);
          if (*programName == NULL) {
            err_info = MEMORY_ERROR;
          } /* if */
        } /* if */
        if (exePath != NULL) {
          *exePath = getExecutablePath(arg_0_temp);
          if (*exePath == NULL) {
            err_info = MEMORY_ERROR;
          } /* if */
        } /* if */
        if (arg_0 != NULL) {
          *arg_0 = arg_0_temp;
        } else {
          FREE_STRI(arg_0_temp);
        } /* if */
      } /* if */
      if (unlikely(err_info != OKAY_NO_ERROR)) {
        raise_error(err_info);
        arg_v = NULL;
      } else {
        arg_v = copyArgv(argc - 1, &argv[1]);
      } /* if */
    }
    logFunction(printf("getArgv(%d, ", argc);
                printArgv(argc, argv);
                printf(", \"%s\"",
                       striAsUnquotedCStri(arg_0 != NULL ? *arg_0 : NULL));
                printf(", \"%s\"",
                       striAsUnquotedCStri(programName != NULL ? *programName : NULL));
                printf(", \"%s\") -->\n",
                       striAsUnquotedCStri(exePath != NULL ? *exePath : NULL)));
    return arg_v;
  } /* getArgv */

#endif



#ifndef OS_STRI_WCHAR
/**
 *  Examine all directories in the search path and look for fileName.
 *  @return the path to the executable, or
 *          NULL if it was not found.
 */
striType examineSearchPath (const const_striType fileName)

  {
    rtlArrayType searchPath;
    memSizeType searchPathSize;
    memSizeType pos;
    striType aPath;
    striType result;

  /* examineSearchPath */
    logFunction(printf("examineSearchPath\n"););
    result = NULL;
    searchPath = cmdGetSearchPath();
    if (searchPath != NULL) {
      searchPathSize = arraySize(searchPath);
      for (pos = 0; result == NULL && pos < searchPathSize; pos++) {
        aPath = searchPath->arr[pos].value.striValue;
        if (aPath->size != 0 && aPath->mem[aPath->size - 1] != (charType) '/') {
          strPush(&aPath, (charType) '/');
        } /* if */
        strAppend(&aPath, fileName);
        if (cmdFileType(aPath) == FILE_REGULAR) {
          result = aPath;
        } else {
          FREE_STRI(aPath);
        } /* if */
      } /* for */
      for (; pos < searchPathSize; pos++) {
        aPath = searchPath->arr[pos].value.striValue;
        FREE_STRI(aPath);
      } /* for */
      FREE_RTL_ARRAY(searchPath, searchPathSize);
    } /* if */
    logFunction(printf("examineSearchPath --> \"%s\"\n",
                       striAsUnquotedCStri(result)););
    return result;
  } /* examineSearchPath */
#endif



void freeRtlStriArray (rtlArrayType work_array, intType used_max_position)

  {
    memSizeType position;

  /* freeRtlStriArray */
    for (position = 0; position < (uintType) used_max_position; position++) {
      FREE_STRI(work_array->arr[position].value.striValue);
    } /* for */
    FREE_RTL_ARRAY(work_array, (uintType) work_array->max_position);
  } /* freeRtlStriArray */



/**
 *  Fill an array of 'len' objects with the generic value 'element'.
 *  This function uses loop unrolling inspired by Duff's device.
 *  The use of indices relative to pos allows the C compiler
 *  to do more optimizations.
 *  @param dest Destination array with object values.
 *  @param element Generic value to be filled into 'dest'.
 *  @param len Specifies how often 'element' is filled into 'dest'.
 */
static void memsetValue (register rtlObjectType *const dest,
    register const rtlValueUnion element, memSizeType len)

  {
    register memSizeType pos;

  /* memsetValue */
    if (len != 0) {
      pos = (len + 31) & ~(memSizeType) 31;
      switch (len & 31) {
        do {
          case  0: dest[pos -  1].value = element;
          case 31: dest[pos -  2].value = element;
          case 30: dest[pos -  3].value = element;
          case 29: dest[pos -  4].value = element;
          case 28: dest[pos -  5].value = element;
          case 27: dest[pos -  6].value = element;
          case 26: dest[pos -  7].value = element;
          case 25: dest[pos -  8].value = element;
          case 24: dest[pos -  9].value = element;
          case 23: dest[pos - 10].value = element;
          case 22: dest[pos - 11].value = element;
          case 21: dest[pos - 12].value = element;
          case 20: dest[pos - 13].value = element;
          case 19: dest[pos - 14].value = element;
          case 18: dest[pos - 15].value = element;
          case 17: dest[pos - 16].value = element;
          case 16: dest[pos - 17].value = element;
          case 15: dest[pos - 18].value = element;
          case 14: dest[pos - 19].value = element;
          case 13: dest[pos - 20].value = element;
          case 12: dest[pos - 21].value = element;
          case 11: dest[pos - 22].value = element;
          case 10: dest[pos - 23].value = element;
          case  9: dest[pos - 24].value = element;
          case  8: dest[pos - 25].value = element;
          case  7: dest[pos - 26].value = element;
          case  6: dest[pos - 27].value = element;
          case  5: dest[pos - 28].value = element;
          case  4: dest[pos - 29].value = element;
          case  3: dest[pos - 30].value = element;
          case  2: dest[pos - 31].value = element;
          case  1: dest[pos - 32].value = element;
        } while ((pos -= 32) != 0);
      } /* switch */
    } /* if */
  } /* memsetValue */



/**
 *  Append the array 'extension' to the array 'arr_variable'.
 *  @exception MEMORY_ERROR Not enough memory for the concatenated
 *             array.
 */
void arrAppend (rtlArrayType *const arr_variable, const rtlArrayType extension)

  {
    rtlArrayType arr_to;
    memSizeType new_size;
    memSizeType arr_to_size;
    memSizeType extension_size;

  /* arrAppend */
    logFunction(printf("arrAppend(%s" FMT_U_MEM " (array[" FMT_D " .. "
                                  FMT_D "]), " FMT_U_MEM " (array["
                                  FMT_D " .. " FMT_D "]))\n",
                       arr_variable == NULL || *arr_variable == NULL ?
                           "NULL " : "",
                       arr_variable != NULL && *arr_variable != NULL ?
                           (memSizeType) *arr_variable : (memSizeType) 0,
                       arr_variable != NULL && *arr_variable != NULL ?
                           (*arr_variable)->min_position : (intType) 1,
                       arr_variable != NULL && *arr_variable != NULL ?
                           (*arr_variable)->max_position : (intType) 0,
                       (memSizeType) extension,
                       extension != NULL ?
                           extension->min_position : (intType) 1,
                       extension != NULL ?
                           extension->max_position : (intType) 0););
    extension_size = arraySize(extension);
    if (extension_size != 0) {
      arr_to = *arr_variable;
      arr_to_size = arraySize(arr_to);
      if (unlikely(arr_to_size > MAX_RTL_ARR_LEN - extension_size ||
                   arr_to->max_position > (intType) (MAX_MEM_INDEX - extension_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        new_size = arr_to_size + extension_size;
        if (unlikely(!REALLOC_RTL_ARRAY(arr_to, arr_to, new_size))) {
          raise_error(MEMORY_ERROR);
        } else {
          COUNT3_RTL_ARRAY(arr_to_size, new_size);
          *arr_variable = arr_to;
          arr_to->max_position = arrayMaxPos(arr_to->min_position, new_size);
          memcpy(&arr_to->arr[arr_to_size], extension->arr,
                 (size_t) (extension_size * sizeof(rtlObjectType)));
          FREE_RTL_ARRAY(extension, extension_size);
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("arrAppend --> " FMT_U_MEM " (array["
                                      FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_variable,
                       (*arr_variable)->min_position,
                       (*arr_variable)->max_position););
  } /* arrAppend */



rtlArrayType arrArrlit2 (intType start_position, rtlArrayType arr1)

  {
    memSizeType result_size;

  /* arrArrlit2 */
    logFunction(printf("arrArrlit2(" FMT_D ", " FMT_U_MEM " (array["
                                   FMT_D " .. " FMT_D "]))\n",
                       start_position, (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0););
    result_size = arraySize(arr1);
    if (unlikely(start_position < MIN_MEM_INDEX ||
                 start_position > MAX_MEM_INDEX ||
                 (result_size != 0 &&
                  start_position > (intType) (MAX_MEM_INDEX - result_size + 1)) ||
                 (result_size == 0 && start_position == MIN_MEM_INDEX))) {
      logError(printf("arrArrlit2(" FMT_D ", arr1 (array[" FMT_D " .. "
                      FMT_D "])): "
                      "Minimum or maximum index out of range.\n",
                      start_position,
                      arr1->min_position, arr1->max_position););
      raise_error(RANGE_ERROR);
      arr1 = NULL;
    } else {
      arr1->min_position = start_position;
      arr1->max_position = arrayMaxPos(start_position, result_size);
    } /* if */
    logFunction(printf("arrArrlit2 --> " FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "])\n",
                       (memSizeType) arr1,
                       arr1 != NULL ?
                           arr1->min_position : (intType) 1,
                       arr1 != NULL ?
                           arr1->max_position : (intType) 0););
    return arr1;
  } /* arrArrlit2 */



rtlArrayType arrArrlit3 (intType minIdx, intType maxIdx, rtlArrayType arr1)

  {
    memSizeType result_size;

  /* arrArrlit3 */
    logFunction(printf("arrArrlit3(" FMT_D ", " FMT_D ", " FMT_U_MEM
                                   " (array[" FMT_D " .. " FMT_D "]))\n",
                       minIdx, maxIdx, (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0););
    result_size = arraySize(arr1);
    if (unlikely(minIdx < MIN_MEM_INDEX ||
                 maxIdx > MAX_MEM_INDEX ||
                 maxIdx < minIdx ||
                 result_size != arraySize2(minIdx, maxIdx))) {
      logError(printf("arrArrlit3(" FMT_D ", " FMT_D
                      ", arr1 (array[" FMT_D " .. " FMT_D "])): "
                      "Minimum or maximum index out of range.\n",
                      minIdx, maxIdx,
                      arr1->min_position, arr1->max_position););
      raise_error(RANGE_ERROR);
      arr1 = NULL;
    } else {
      arr1->min_position = minIdx;
      arr1->max_position = maxIdx;
    } /* if */
    logFunction(printf("arrArrlit3 --> " FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "])\n",
                       (memSizeType) arr1,
                       arr1 != NULL ?
                           arr1->min_position : (intType) 1,
                       arr1 != NULL ?
                           arr1->max_position : (intType) 0););
    return arr1;
  } /* arrArrlit3 */



rtlArrayType arrBaselit (const rtlValueUnion element)

  {
    memSizeType result_size;
    rtlArrayType result;

  /* arrBaselit */
    logFunction(printf("arrBaselit(" FMT_U_GEN ")\n", element.genericValue););
    result_size = 1;
    if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
      raise_error(MEMORY_ERROR);
    } else {
      result->min_position = 1;
      result->max_position = 1;
      result->arr[0].value = element;
    } /* if */
    logFunction(printf("arrBaselit --> " FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrBaselit */



rtlArrayType arrBaselit2 (intType start_position, const rtlValueUnion element)

  {
    memSizeType result_size;
    rtlArrayType result;

  /* arrBaselit2 */
    logFunction(printf("arrBaselit2(" FMT_D ", " FMT_U_GEN ")\n",
                       start_position, element.genericValue););
    result_size = 1;
    if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
      raise_error(MEMORY_ERROR);
    } else {
      result->min_position = start_position;
      result->max_position = start_position;
      result->arr[0].value = element;
    } /* if */
    logFunction(printf("arrBaselit2 --> " FMT_U_MEM " (array[" FMT_D
                                        " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrBaselit2 */



rtlArrayType arrBaselit3 (intType minIdx, intType maxIdx, const rtlValueUnion element)

  {
    memSizeType result_size;
    rtlArrayType result;

  /* arrBaselit3 */
    logFunction(printf("arrBaselit3(" FMT_D ", " FMT_D ", "
                       FMT_U_GEN ")\n",
                       minIdx, maxIdx, element.genericValue););
    if (unlikely(minIdx < MIN_MEM_INDEX ||
                 maxIdx > MAX_MEM_INDEX ||
                 minIdx != maxIdx)) {
      logError(printf("arrBaselit3(" FMT_D ", " FMT_D ", "
                      FMT_U_MEM "): "
                      "Minimum or maximum index out of range.\n",
                      minIdx, maxIdx, element.genericValue););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      result_size = 1;
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = minIdx;
        result->max_position = minIdx;
        result->arr[0].value = element;
      } /* if */
    } /* if */
    logFunction(printf("arrBaselit3 --> " FMT_U_MEM " (array[" FMT_D
                                        " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrBaselit3 */



/**
 *  Concatenate two arrays.
 *  @return the result of the concatenation.
 *  @exception MEMORY_ERROR Not enough memory for the concatenated
 *             array.
 */
rtlArrayType arrCat (rtlArrayType arr1, const rtlArrayType arr2)

  {
    memSizeType arr1_size;
    memSizeType arr2_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrCat */
    logFunction(printf("arrCat(" FMT_U_MEM " (array[" FMT_D " .. "
                               FMT_D "]), " FMT_U_MEM " (array["
                               FMT_D " .. " FMT_D "]))\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       (memSizeType) arr2,
                       arr2 != NULL ? arr2->min_position : (intType) 1,
                       arr2 != NULL ? arr2->max_position : (intType) 0););
    arr1_size = arraySize(arr1);
    arr2_size = arraySize(arr2);
    if (unlikely(arr1_size > MAX_RTL_ARR_LEN - arr2_size ||
                 arr1->max_position > (intType) (MAX_MEM_INDEX - arr2_size))) {
      raise_error(MEMORY_ERROR);
      result = NULL;
    } else {
      result_size = arr1_size + arr2_size;
      if (unlikely(!REALLOC_RTL_ARRAY(result, arr1, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        COUNT3_RTL_ARRAY(arr1_size, result_size);
        result->max_position = arrayMaxPos(result->min_position, result_size);
        memcpy(&result->arr[arr1_size], arr2->arr, arr2_size * sizeof(rtlObjectType));
        FREE_RTL_ARRAY(arr2, arr2_size);
      } /* if */
    } /* if */
    logFunction(printf("arrCat --> " FMT_U_MEM " (array[" FMT_D
                                   " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrCat */



/**
 *  Concatenate an array and an element.
 *  @return the result of the concatenation.
 *  @exception MEMORY_ERROR Not enough memory for the concatenated
 *             array.
 */
rtlArrayType arrExtend (rtlArrayType arr1, const rtlValueUnion element)

  {
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrExtend */
    logFunction(printf("arrExtend(" FMT_U_MEM " (array[" FMT_D " .. "
                                  FMT_D "]), " FMT_U_GEN ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       element.genericValue););
    arr1_size = arraySize(arr1);
    if (unlikely(arr1_size > MAX_RTL_ARR_LEN - 1 ||
                 arr1->max_position > (intType) (MAX_MEM_INDEX - 1))) {
      raise_error(MEMORY_ERROR);
      result = NULL;
    } else {
      result_size = arr1_size + 1;
      if (unlikely(!REALLOC_RTL_ARRAY(result, arr1, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        COUNT3_RTL_ARRAY(arr1_size, result_size);
        result->max_position++;
        result->arr[arr1_size].value = element;
      } /* if */
    } /* if */
    logFunction(printf("arrExtend --> " FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrExtend */



/**
 *  Free the memory referred by 'oldArray'.
 *  This function is used by the compiler to define array destructor
 *  functions. It is asssumed that, before arrFree is called,
 *  destructors have been called for all elements of 'oldArray'.
 *  After arrFree is left 'oldArray' refers to not existing memory.
 *  The memory where 'oldArray' is stored can be freed afterwards.
 */
void arrFree (rtlArrayType oldArray)

  {
    memSizeType size;

  /* arrFree */
    logFunction(printf("arrFree(" FMT_U_MEM " (array[" FMT_D
                                " .. " FMT_D "])\n",
                       (memSizeType) oldArray,
                       oldArray != NULL ?
                           oldArray->min_position : (intType) 1,
                       oldArray != NULL ?
                           oldArray->max_position : (intType) 0););
    size = arraySize(oldArray);
    FREE_RTL_ARRAY(oldArray, size);
    logFunction(printf("arrFree -->\n"););
  } /* arrFree */



/**
 *  Generate an array from the concatenation of two elements.
 *  @return the result of the concatenation.
 *  @exception MEMORY_ERROR Not enough memory for the concatenated
 *             array.
 */
rtlArrayType arrGen (const rtlValueUnion element1, const rtlValueUnion element2)

  {
    memSizeType result_size;
    rtlArrayType result;

  /* arrGen */
    logFunction(printf("arrGen(" FMT_U_GEN ", " FMT_U_GEN ")\n",
                       element1.genericValue, element2.genericValue););
    result_size = 2;
    if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
      raise_error(MEMORY_ERROR);
    } else {
      result->min_position = 1;
      result->max_position = 2;
      result->arr[0].value = element1;
      result->arr[1].value = element2;
    } /* if */
    logFunction(printf("arrGen --> " FMT_U_MEM " (array[" FMT_D
                                   " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrGen */



#if ALLOW_RTL_ARRAY_SLICES
/**
 *  Get a sub array ending at the position 'stop'.
 *  This function is used by the compiler to avoid copying array data.
 *  The 'slice' is initialized to refer to the head of 'arr1'
 *  @exception INDEX_ERROR The stop position is less than pred(minIdx(arr1)).
 */
void arrHeadSlice (const const_rtlArrayType arr1, intType stop,
    rtlArrayType slice)

  {
    memSizeType arr1_size;

  /* arrHeadSlice */
    logFunction(printf("arrHeadSlice(" FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "]), " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       stop););
    arr1_size = arraySize(arr1);
    if (stop >= arr1->min_position && arr1_size >= 1) {
      if (stop > arr1->max_position) {
        stop = arr1->max_position;
      } /* if */
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      slice->min_position = arr1->min_position;
      slice->max_position = stop;
      slice->arr = arr1->arr;
    } else if (unlikely(stop < arr1->min_position - 1)) {
      logError(printf("arrHeadSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Stop less than pred(minIdx(arr1)).\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(INDEX_ERROR);
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrHeadSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(RANGE_ERROR);
    } else {
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      SET_RTL_ARRAY_SLICE_EMPTY(slice);
      slice->min_position = arr1->min_position;
      slice->max_position = arr1->min_position - 1;
    } /* if */
    logFunction(printf("arrHeadSlice --> " FMT_U_MEM " (array[" FMT_D
                                          " .. " FMT_D "])\n",
                       (memSizeType) slice->arr,
                       slice->min_position,
                       slice->max_position););
  } /* arrHeadSlice */

#endif



/**
 *  Get a sub array ending at the position 'stop'.
 *  @return the sub array ending at the stop position.
 *  @exception INDEX_ERROR The stop position is less than pred(minIdx(arr1)).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrHead (const const_rtlArrayType arr1, intType stop)

  {
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrHead */
    logFunction(printf("arrHead(" FMT_U_MEM " (array[" FMT_D
                                " .. " FMT_D "]), " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       stop););
    arr1_size = arraySize(arr1);
    if (stop >= arr1->min_position && arr1_size >= 1) {
      if (stop > arr1->max_position) {
        stop = arr1->max_position;
      } /* if */
      result_size = arraySize2(arr1->min_position, stop);
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = arr1->min_position;
        result->max_position = stop;
        memcpy(result->arr, arr1->arr,
               (size_t) (result_size * sizeof(rtlObjectType)));
      } /* if */
    } else if (unlikely(stop < arr1->min_position - 1)) {
      logError(printf("arrHead(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Stop less than pred(minIdx(arr1)).\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrHead(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrHead --> " FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrHead */



/**
 *  Get a sub array ending at the position 'stop'.
 *  ArrHeadTemp is used by the compiler if 'arr_temp' is a temporary
 *  value that can be reused.
 *  @return the sub array ending at the stop position.
 *  @exception INDEX_ERROR The stop position is less than pred(minIdx(arr1)).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrHeadTemp (rtlArrayType *arr_temp, intType stop)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType new_arr1;
    rtlArrayType result;

  /* arrHeadTemp */
    logFunction(printf("arrHeadTemp(%s" FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "]), " FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       stop););
    arr1 = *arr_temp;
    arr1_size = arraySize(arr1);
    if (stop >= arr1->min_position && arr1_size >= 1) {
      if (stop >= arr1->max_position) {
        result = arr1;
        *arr_temp = NULL;
      } else {
        result_size = arraySize2(arr1->min_position, stop);
        if (unlikely(!ALLOC_RTL_ARRAY(new_arr1, arr1_size - result_size))) {
          raise_error(MEMORY_ERROR);
          result = NULL;
        } else {
          new_arr1->min_position = stop + 1;
          new_arr1->max_position = arr1->max_position;
          memcpy(new_arr1->arr, &arr1->arr[result_size],
                 (size_t) ((arr1_size - result_size) * sizeof(rtlObjectType)));
          if (unlikely(!REALLOC_RTL_ARRAY(result, arr1, result_size))) {
            FREE_RTL_ARRAY(new_arr1, arr1_size - result_size);
            raise_error(MEMORY_ERROR);
          } else {
            COUNT3_RTL_ARRAY(arr1_size, result_size);
            result->max_position = stop;
            *arr_temp = new_arr1;
          } /* if */
        } /* if */
      } /* if */
    } else if (unlikely(stop < arr1->min_position - 1)) {
      logError(printf("arrHeadTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Stop less than pred(minIdx(arr1)).\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrHeadTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, stop););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrHeadTemp(" FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "]), " FMT_D
                                    ") --> " FMT_U_MEM " (array["
                                    FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_temp,
                       *arr_temp != NULL ? (*arr_temp)->min_position : 1,
                       *arr_temp != NULL ? (*arr_temp)->max_position : 0,
                       stop, (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrHeadTemp */



/**
 *  Access one element from the array 'arr_temp'.
 *  The compiler uses this function if the array is destroyed
 *  after the indexing. To avoid problems the indexed element is
 *  removed from the array.
 *  @return the element with the specified 'position' from 'arr_temp'.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(arr) or
 *                         greater than maxIdx(arr)
 */
rtlValueUnion arrIdxTemp (rtlArrayType *arr_temp, intType position)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    rtlArrayType resized_arr1;
    rtlValueUnion result;

  /* arrIdxTemp */
    logFunction(printf("arrIdxTemp(%s" FMT_U_MEM " (array[" FMT_D
                                   " .. " FMT_D "]), " FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       position););
    arr1 = *arr_temp;
    if (unlikely(position < arr1->min_position ||
                 position > arr1->max_position)) {
      logError(printf("arrIdxTemp(arr1, " FMT_D "): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      position, arr1->min_position, arr1->max_position););
      raise_error(INDEX_ERROR);
      result.genericValue = 0;
    } else {
      arr1_size = arraySize(arr1);
      result = arr1->arr[position - arr1->min_position].value;
      if (position != arr1->max_position) {
        arr1->arr[position - arr1->min_position].value =
            arr1->arr[arr1_size - 1].value;
      } /* if */
      if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - 1))) {
        raise_error(MEMORY_ERROR);
      } else {
        COUNT3_RTL_ARRAY(arr1_size, arr1_size - 1);
        resized_arr1->max_position--;
        *arr_temp = resized_arr1;
      } /* if */
    } /* if */
    logFunction(printf("arrIdxTemp --> " FMT_U_GEN "\n", result.genericValue););
    return result;
  } /* arrIdxTemp */



/**
 *  Insert 'element' at 'position' into 'arr_to'.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(arr) or
 *                         greater than succ(maxIdx(arr))
 */
void arrInsert (rtlArrayType *arr_to, intType position, rtlValueUnion element)

  {
    rtlArrayType arr1;
    rtlArrayType resized_arr1;
    rtlObjectType *array_pointer;
    memSizeType arr1_size;

  /* arrInsert */
    logFunction(printf("arrInsert(%s" FMT_U_MEM " (array[" FMT_D
                                  " .. " FMT_D "]), " FMT_D ", "
                                  FMT_U_GEN ")\n",
                       arr_to == NULL || *arr_to == NULL ?
                           "NULL " : "",
                       arr_to != NULL && *arr_to != NULL ?
                           (memSizeType) *arr_to : (memSizeType) 0,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->min_position : (intType) 1,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->max_position : (intType) 0,
                       position, element.genericValue););
    arr1 = *arr_to;
    if (unlikely(arr1->max_position == MAX_MEM_INDEX)) {
      logError(printf("arrInsert(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Array cannot be enlarged.\n",
                      arr1->min_position, arr1->max_position,
                      position););
      raise_error(MEMORY_ERROR);
    } else if (unlikely(position < arr1->min_position ||
                        position > arr1->max_position + 1)) {
      logError(printf("arrInsert(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      arr1->min_position, arr1->max_position,
                      position, arr1->min_position, arr1->max_position + 1););
      raise_error(INDEX_ERROR);
    } else {
      arr1_size = arraySize(arr1);
      if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size + 1))) {
        raise_error(MEMORY_ERROR);
      } else {
        arr1 = resized_arr1;
        COUNT3_RTL_ARRAY(arr1_size, arr1_size + 1);
        array_pointer = arr1->arr;
        memmove(&array_pointer[position - arr1->min_position + 1],
            &array_pointer[position - arr1->min_position],
            arraySize2(position, arr1->max_position) * sizeof(rtlObjectType));
        array_pointer[position - arr1->min_position].value = element;
        arr1->max_position++;
        *arr_to = arr1;
      } /* if */
    } /* if */
    logFunction(printf("arrInsert --> " FMT_U_MEM " (array["
                                      FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_to,
                       (*arr_to)->min_position,
                       (*arr_to)->max_position););
  } /* arrInsert */



/**
 *  Insert 'elements' at 'position' into 'arr1'.
 *  ArrInsertArray is used by the compiler, if 'elements' is not temporary
 *  and plain values are in the 'elements' array. The plain values from
 *  the 'elements' array are copied and the 'elements' array is left as is.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(arr1) or
 *                         greater than succ(maxIdx(arr1))
 */
void arrInsertArray (rtlArrayType *arr_to, intType position,
    rtlArrayType elements)

  {
    rtlArrayType arr1;
    rtlArrayType new_array;
    memSizeType new_size;
    memSizeType arr1_size;
    memSizeType elements_size;

  /* arrInsertArray */
    logFunction(printf("arrInsertArray(%s" FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "]), " FMT_D
                                       ", " FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "]))\n",
                       arr_to == NULL || *arr_to == NULL ?
                           "NULL " : "",
                       arr_to != NULL && *arr_to != NULL ?
                           (memSizeType) *arr_to : (memSizeType) 0,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->min_position : (intType) 1,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->max_position : (intType) 0,
                       position, (memSizeType) elements,
                       elements != NULL ?
                           elements->min_position : (intType) 1,
                       elements != NULL ?
                           elements->max_position : (intType) 0););
    arr1 = *arr_to;
    elements_size = arraySize(elements);
    if (unlikely(arr1->max_position > (intType) (MAX_MEM_INDEX - elements_size))) {
      logError(printf("arrInsertArray(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Array cannot be enlarged.\n",
                      arr1->min_position, arr1->max_position,
                      position););
      raise_error(MEMORY_ERROR);
    } else if (unlikely(position < arr1->min_position ||
                        position > arr1->max_position + 1)) {
      logError(printf("arrInsertArray(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      arr1->min_position, arr1->max_position,
                      position, arr1->min_position, arr1->max_position + 1););
      raise_error(INDEX_ERROR);
    } else {
      if (elements_size != 0) {
        arr1_size = arraySize(arr1);
        if (unlikely(arr1_size > MAX_RTL_ARR_LEN - elements_size)) {
          raise_error(MEMORY_ERROR);
        } else {
          new_size = arr1_size + elements_size;
          if (unlikely(!ALLOC_RTL_ARRAY(new_array, new_size))) {
            raise_error(MEMORY_ERROR);
          } else {
            new_array->min_position = arr1->min_position;
            new_array->max_position = arrayMaxPos(new_array->min_position, new_size);
            memcpy(new_array->arr, arr1->arr,
                   arrayIndex(arr1 ,position) * sizeof(rtlObjectType));
            memcpy(&new_array->arr[arrayIndex(new_array, position)], elements->arr,
                   elements_size * sizeof(rtlObjectType));
            memcpy(&new_array->arr[arrayIndex(new_array, position + (intType) elements_size)],
                   &arr1->arr[arrayIndex(arr1, position)],
                   arraySize2(position, arr1->max_position) * sizeof(rtlObjectType));
            FREE_RTL_ARRAY(arr1, arr1_size);
            *arr_to = new_array;
          } /* if */
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("arrInsertArray --> " FMT_U_MEM " (array["
                                           FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_to,
                       (*arr_to)->min_position,
                       (*arr_to)->max_position););
  } /* arrInsertArray */



/**
 *  Insert 'elements' at 'position' into 'arr1'.
 *  ArrInsertArrayTemp is used by the compiler, if 'elements' is a temporary
 *  value and pointers are in the 'elements' array. The pointers from the
 *  'elements' array are moved and the 'elements' array is freed.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(arr1) or
 *                         greater than succ(maxIdx(arr1))
 */
void arrInsertArrayTemp (rtlArrayType *arr_to, intType position,
    rtlArrayType elements)

  {
    rtlArrayType arr1;
    rtlArrayType resized_arr1;
    rtlObjectType *array_pointer;
    memSizeType new_size;
    memSizeType arr1_size;
    memSizeType elements_size;

  /* arrInsertArrayTemp */
    logFunction(printf("arrInsertArrayTemp(%s" FMT_U_MEM " (array[" FMT_D
                                           " .. " FMT_D "]), " FMT_D
                                           ", " FMT_U_MEM " (array[" FMT_D
                                           " .. " FMT_D "]))\n",
                       arr_to == NULL || *arr_to == NULL ?
                           "NULL " : "",
                       arr_to != NULL && *arr_to != NULL ?
                           (memSizeType) *arr_to : (memSizeType) 0,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->min_position : (intType) 1,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->max_position : (intType) 0,
                       position, (memSizeType) elements,
                       elements->min_position, elements->max_position););
    arr1 = *arr_to;
    elements_size = arraySize(elements);
    if (unlikely(arr1->max_position > (intType) (MAX_MEM_INDEX - elements_size))) {
      logError(printf("arrInsertArrayTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Array cannot be enlarged.\n",
                      arr1->min_position, arr1->max_position,
                      position););
      raise_error(MEMORY_ERROR);
    } else if (unlikely(position < arr1->min_position ||
                        position > arr1->max_position + 1)) {
      logError(printf("arrInsertArrayTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", *): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      arr1->min_position, arr1->max_position,
                      position, arr1->min_position, arr1->max_position + 1););
      raise_error(INDEX_ERROR);
    } else {
      if (elements_size != 0) {
        arr1_size = arraySize(arr1);
        if (unlikely(arr1_size > MAX_RTL_ARR_LEN - elements_size)) {
          raise_error(MEMORY_ERROR);
        } else {
          new_size = arr1_size + elements_size;
          if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, new_size))) {
            raise_error(MEMORY_ERROR);
          } else {
            COUNT3_RTL_ARRAY(arr1_size, new_size);
            *arr_to = resized_arr1;
            array_pointer = resized_arr1->arr;
            memmove(&array_pointer[arrayIndex(resized_arr1, position) + elements_size],
                    &array_pointer[arrayIndex(resized_arr1, position)],
                    arraySize2(position, resized_arr1->max_position) * sizeof(rtlObjectType));
            memcpy(&array_pointer[arrayIndex(resized_arr1, position)],
                   elements->arr, elements_size * sizeof(rtlObjectType));
            resized_arr1->max_position = arrayMaxPos(resized_arr1->min_position, new_size);
            FREE_RTL_ARRAY(elements, elements_size);
          } /* if */
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("arrInsertArrayTemp --> " FMT_U_MEM " (array["
                                               FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_to,
                       (*arr_to)->min_position,
                       (*arr_to)->max_position););
  } /* arrInsertArrayTemp */



/**
 *  Allocate memory for an array with given min and max positions.
 *  The min and max positions of the created array are set.
 *  @return A reference to the memory suitable for the array.
 *  @exception MEMORY_ERROR The min or max index is not in the
 *             allowed range, or there is not enough memory to
 *             allocate the array.
 *  @exception RANGE_ERROR If min and max indicate that the array
 *             would have a negative number of elements.
 */
rtlArrayType arrMalloc (intType minPosition, intType maxPosition)

  {
    memSizeType size;
    rtlArrayType result;

  /* arrMalloc */
    logFunction(printf("arrMalloc(" FMT_D ", " FMT_D ")\n",
                       minPosition, maxPosition););
    if (unlikely(minPosition < MIN_MEM_INDEX ||
                 maxPosition > MAX_MEM_INDEX ||
                 (minPosition == MIN_MEM_INDEX &&
                  maxPosition == MAX_MEM_INDEX))) {
      raise_error(MEMORY_ERROR);
      result = NULL;
    } else if (unlikely(minPosition > MIN_MEM_INDEX &&
                        minPosition - 1 > maxPosition)) {
      logError(printf("arrMalloc(" FMT_D ", " FMT_D "): "
                      "MaxPosition less than minPosition - 1.\n",
                      minPosition, maxPosition););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      size = arraySize2(minPosition, maxPosition);
      if (unlikely(size > MAX_RTL_ARR_LEN ||
                   !ALLOC_RTL_ARRAY(result, (memSizeType) size))) {
        raise_error(MEMORY_ERROR);
        result = NULL;
      } else {
        result->min_position = minPosition;
        result->max_position = maxPosition;
      } /* if */
    } /* if */
    logFunction(printf("arrMalloc --> " FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrMalloc */



/**
 *  Assign array 'source' to the 'position' of the 'destination'.
 *   A @:= [B] C;
 *  is equivalent to
 *   A := A[..pred(B)] & C & A[B+length(C)..];
 *  This function is used by the compiler if the element type is
 *  a simple value type.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(destination) or
 *                         elements beyond 'destination' would be overwritten.
 */
void arrPoscpy (const rtlArrayType destination, intType position,
    const const_rtlArrayType source)

  {
    memSizeType sourceSize;

  /* arrPoscpy */
    logFunction(printf("arrPoscpy(" FMT_U_MEM " (array[" FMT_D " .. "
                                    FMT_D "]), " FMT_D ", "
                                    FMT_U_MEM " (array[" FMT_D " .. "
                                    FMT_D "]))\n",
                       (memSizeType) destination,
                       destination != NULL ?
                           destination->min_position : (intType) 1,
                       destination != NULL ?
                           destination->max_position : (intType) 0,
                       position,  (memSizeType) source,
                       source != NULL ?
                           source->min_position : (intType) 1,
                       source != NULL ?
                           source->max_position : (intType) 0););
    sourceSize = arraySize(source);
    if (sourceSize == 0) {
      if (unlikely(position < destination->min_position ||
                   (destination->max_position != INTTYPE_MAX &&
                    position > destination->max_position + 1))) {
        logError(printf("arrPoscpy(" FMT_U_MEM " (array[" FMT_D " .. "
                                     FMT_D "]), " FMT_D ", "
                                     FMT_U_MEM " (array[" FMT_D " .. "
                                     FMT_D "])): "
                                   "Position not in allowed range.\n",
                        (memSizeType) destination,
                        destination != NULL ?
                            destination->min_position : (intType) 1,
                        destination != NULL ?
                            destination->max_position : (intType) 0,
                        position,  (memSizeType) source,
                        source != NULL ?
                            source->min_position : (intType) 1,
                        source != NULL ?
                            source->max_position : (intType) 0););
        raise_error(INDEX_ERROR);
      } /* if */
    } else {
      if (unlikely(position < destination->min_position ||
                   position > destination->max_position ||
                   sourceSize - 1 >
                       (uintType) (destination->max_position - position))) {
        logError(printf("arrPoscpy(" FMT_U_MEM " (array[" FMT_D " .. "
                                     FMT_D "]), " FMT_D ", "
                                     FMT_U_MEM " (array[" FMT_D " .. "
                                     FMT_D "])): "
                                   "Position not in allowed range.\n",
                        (memSizeType) destination,
                        destination != NULL ?
                            destination->min_position : (intType) 1,
                        destination != NULL ?
                            destination->max_position : (intType) 0,
                        position,  (memSizeType) source,
                        source != NULL ?
                            source->min_position : (intType) 1,
                        source != NULL ?
                            source->max_position : (intType) 0););
        raise_error(INDEX_ERROR);
      } else {
        /* It is possible that destination and source overlap.      */
        /* E.g. for the expression: arr @:= [idx1] arr[idx2 len 2]; */
        /* The behavior of memcpy() is undefined if source          */
        /* and destination areas overlap (or are identical).        */
        /* Therefore memmove() is used instead of memcpy().         */
        memmove(&destination->arr[arrayIndex(destination, position)],
                source->arr, sourceSize * sizeof(rtlObjectType));
      } /* if */
    } /* if */
  } /* arrPoscpy */



/**
 *  Append the given 'element' to the array 'arr_variable'.
 *  @exception MEMORY_ERROR Not enough memory for the concatenated
 *             array.
 */
void arrPush (rtlArrayType *const arr_variable, const rtlValueUnion element)

  {
    rtlArrayType arr_to;
    memSizeType new_size;
    memSizeType arr_to_size;

  /* arrPush */
    logFunction(printf("arrPush(%s" FMT_U_MEM " (array[" FMT_D " .. "
                                FMT_D "]), " FMT_U_GEN ")\n",
                       arr_variable == NULL || *arr_variable == NULL ?
                           "NULL " : "",
                       arr_variable != NULL && *arr_variable != NULL ?
                           (memSizeType) *arr_variable : (memSizeType) 0,
                       arr_variable != NULL && *arr_variable != NULL ?
                           (*arr_variable)->min_position : (intType) 1,
                       arr_variable != NULL && *arr_variable != NULL ?
                           (*arr_variable)->max_position : (intType) 0,
                       element.genericValue););
    arr_to = *arr_variable;
    arr_to_size = arraySize(arr_to);
    if (unlikely(arr_to_size > MAX_RTL_ARR_LEN - 1 ||
                 arr_to->max_position > (intType) (MAX_MEM_INDEX - 1))) {
      raise_error(MEMORY_ERROR);
    } else {
      new_size = arr_to_size + 1;
      if (unlikely(!REALLOC_RTL_ARRAY(arr_to, arr_to, new_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        COUNT3_RTL_ARRAY(arr_to_size, new_size);
        *arr_variable = arr_to;
        arr_to->max_position ++;
        arr_to->arr[arr_to_size].value = element;
      } /* if */
    } /* if */
    logFunction(printf("arrPush --> " FMT_U_MEM " (array["
                                    FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_variable,
                       (*arr_variable)->min_position,
                       (*arr_variable)->max_position););
  } /* arrPush */



#if ALLOW_RTL_ARRAY_SLICES
/**
 *  Get a sub array from the position 'start' to the position 'stop'.
 *  This function is used by the compiler to avoid copying array data.
 *  The 'slice' is initialized to refer to the range of 'arr1'
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the stop position is less than pred(start).
 */
void arrRangeSlice (const const_rtlArrayType arr1, intType start, intType stop,
    rtlArrayType slice)

  {
    memSizeType arr1_size;
    memSizeType result_size;

  /* arrRangeSlice */
    logFunction(printf("arrRangeSlice(" FMT_U_MEM " (array[" FMT_D " .. "
                                      FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start, stop););
    arr1_size = arraySize(arr1);
    if (unlikely(start < arr1->min_position)) {
      logError(printf("arrRangeSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
    } else if (stop >= start && start <= arr1->max_position &&
        stop >= arr1->min_position && arr1_size >= 1) {
      if (stop > arr1->max_position) {
        stop = arr1->max_position;
      } /* if */
      result_size = arraySize2(start, stop);
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      slice->min_position = arr1->min_position;
      slice->max_position = arrayMaxPos(arr1->min_position, result_size);
      slice->arr = &arr1->arr[arrayIndex(arr1, start)];
    } else if (unlikely(stop < start - 1)) {
      logError(printf("arrRangeSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Stop less than start - 1.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrRangeSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(RANGE_ERROR);
    } else {
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      SET_RTL_ARRAY_SLICE_EMPTY(slice);
      slice->min_position = arr1->min_position;
      slice->max_position = arr1->min_position - 1;
    } /* if */
    logFunction(printf("arrRangeSlice --> " FMT_U_MEM " (array[" FMT_D
                                          " .. " FMT_D "])\n",
                       (memSizeType) slice->arr,
                       slice->min_position,
                       slice->max_position););
  } /* arrRangeSlice */

#endif



/**
 *  Get a sub array from the position 'start' to the position 'stop'.
 *  @return the sub array from position 'start' to 'stop'.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the stop position is less than pred(start).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrRange (const const_rtlArrayType arr1, intType start, intType stop)

  {
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrRange */
    logFunction(printf("arrRange(" FMT_U_MEM " (array[" FMT_D " .. "
                                 FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start, stop););
    arr1_size = arraySize(arr1);
    if (unlikely(start < arr1->min_position)) {
      logError(printf("arrRange(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (stop >= start && start <= arr1->max_position &&
        stop >= arr1->min_position && arr1_size >= 1) {
      if (stop > arr1->max_position) {
        stop = arr1->max_position;
      } /* if */
      result_size = arraySize2(start, stop);
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = arr1->min_position;
        result->max_position = arrayMaxPos(arr1->min_position, result_size);
        memcpy(result->arr, &arr1->arr[arrayIndex(arr1, start)],
               (size_t) (result_size * sizeof(rtlObjectType)));
      } /* if */
    } else if (unlikely(stop < start - 1)) {
      logError(printf("arrRange(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Stop less than start - 1.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrRange(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrRange --> " FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrRange */



/**
 *  Get a sub array from the position 'start' to the position 'stop'.
 *  ArrRangeTemp is used by the compiler if 'arr_temp' is a temporary
 *  value that can be reused.
 *  @return the sub array from position 'start' to 'stop'.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the stop position is less than pred(start).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrRangeTemp (rtlArrayType *arr_temp, intType start, intType stop)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    memSizeType result_size;
    memSizeType start_idx;
    memSizeType stop_idx;
    rtlArrayType resized_arr1;
    rtlArrayType result;

  /* arrRangeTemp */
    logFunction(printf("arrRangeTemp(%s" FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "]), " FMT_D ", "
                                     FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       start, stop););
    arr1 = *arr_temp;
    arr1_size = arraySize(arr1);
    if (unlikely(start < arr1->min_position)) {
      logError(printf("arrRangeTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (stop >= start && start <= arr1->max_position && arr1_size >= 1) {
      if (stop > arr1->max_position) {
        stop = arr1->max_position;
      } /* if */
      result_size = arraySize2(start, stop);
      if (result_size == arr1_size) {
        result = arr1;
        *arr_temp = NULL;
      } else {
        if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
          raise_error(MEMORY_ERROR);
        } else {
          result->min_position = arr1->min_position;
          result->max_position = arrayMaxPos(arr1->min_position, result_size);
          start_idx = arrayIndex(arr1, start);
          stop_idx = arrayIndex(arr1, stop);
          memcpy(result->arr, &arr1->arr[start_idx],
                 (size_t) (result_size * sizeof(rtlObjectType)));
          memmove(&arr1->arr[start_idx], &arr1->arr[stop_idx + 1],
                  (size_t) ((arr1_size - stop_idx - 1) * sizeof(rtlObjectType)));
          if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - result_size))) {
            /* A realloc, which shrinks memory, usually succeeds. */
            /* The probability that this code path is executed is */
            /* probably zero. In case of a failed realloc the     */
            /* data of arr1 is still intact. The code below       */
            /* restores the old value of arr1.                    */
            memcpy(&arr1->arr[arr1_size - result_size], result->arr,
                   (size_t) (result_size * sizeof(rtlObjectType)));
            FREE_RTL_ARRAY(result, result_size);
            raise_error(MEMORY_ERROR);
            result = NULL;
          } else {
            COUNT3_RTL_ARRAY(arr1_size, arr1_size - result_size);
            resized_arr1->max_position = arrayMaxPos(resized_arr1->min_position,
                                                     arr1_size - result_size);
            *arr_temp = resized_arr1;
          } /* if */
        } /* if */
      } /* if */
    } else if (unlikely(stop < start - 1)) {
      logError(printf("arrRangeTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Stop less than start - 1.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrRangeTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, stop););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrRangeTemp(" FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "]), " FMT_D
                                     ", " FMT_D ") --> " FMT_U_MEM
                                     " (array[" FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_temp,
                       *arr_temp != NULL ? (*arr_temp)->min_position : 1,
                       *arr_temp != NULL ? (*arr_temp)->max_position : 0,
                       start, stop, (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrRangeTemp */



/**
 *  Reallocate memory for an array from 'oldSize' to 'newSize'.
 *  This function is used by the compiler if an array is copied
 *  and the sizes of source and destination array are different.
 *  @return A reference to the memory of the array with 'newSize'.
 *  @exception MEMORY_ERROR There is not enough memory to
 *             reallocate the array.
 */
rtlArrayType arrRealloc (rtlArrayType arr, memSizeType oldSize, memSizeType newSize)

  {
    rtlArrayType resized_arr;

  /* arrRealloc */
    logFunction(printf("arrRealloc(" FMT_U_MEM " (array[" FMT_D
                                   " .. " FMT_D "]), " FMT_U_MEM ", "
                                  FMT_U_MEM ")\n",
                       (memSizeType) arr,
                       arr != NULL ? arr->min_position : (intType) 1,
                       arr != NULL ? arr->max_position : (intType) 0,
                       oldSize, newSize););
    if (unlikely(!REALLOC_RTL_ARRAY(resized_arr, arr, newSize))) {
      if (oldSize >= newSize) {
        resized_arr = arr;
      } /* if */
      raise_error(MEMORY_ERROR);
    } else {
      COUNT3_RTL_ARRAY(oldSize, newSize);
    } /* if */
    logFunction(printf("arrRealloc --> " FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "])\n",
                       (memSizeType) resized_arr,
                       resized_arr != NULL ?
                           resized_arr->min_position : 1,
                       resized_arr != NULL ?
                           resized_arr->max_position : 0););
    return resized_arr;
  } /* arrRealloc */



/**
 *  Remove the element with 'position' from 'arr_to' and return the removed element.
 *  @return the removed element.
 *  @exception INDEX_ERROR If 'position' is less than minIdx(arr) or
 *                         greater than maxIdx(arr)
 */
rtlValueUnion arrRemove (rtlArrayType *arr_to, intType position)

  {
    rtlArrayType arr1;
    rtlArrayType resized_arr1;
    rtlObjectType *array_pointer;
    memSizeType arr1_size;
    rtlValueUnion result;

  /* arrRemove */
    logFunction(printf("arrRemove(%s" FMT_U_MEM " (array[" FMT_D
                                  " .. " FMT_D "]), " FMT_D ")\n",
                       arr_to == NULL || *arr_to == NULL ?
                           "NULL " : "",
                       arr_to != NULL && *arr_to != NULL ?
                           (memSizeType) *arr_to : (memSizeType) 0,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->min_position : (intType) 1,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->max_position : (intType) 0,
                       position););
    arr1 = *arr_to;
    arr1_size = arraySize(arr1);
    if (unlikely(position < arr1->min_position ||
                 position > arr1->max_position)) {
      logError(printf("arrRemove(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      arr1->min_position, arr1->max_position,
                      position, arr1->min_position, arr1->max_position););
      raise_error(INDEX_ERROR);
      result.genericValue = 0;
    } else if (unlikely(arr1_size == 1 && position == MIN_MEM_INDEX)) {
      logError(printf("arrRemove(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create an empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      position););
      raise_error(RANGE_ERROR);
      result.genericValue = 0;
    } else {
      array_pointer = arr1->arr;
      result = array_pointer[position - arr1->min_position].value;
      memmove(&array_pointer[position - arr1->min_position],
          &array_pointer[position - arr1->min_position + 1],
          (arraySize2(position, arr1->max_position) - 1) * sizeof(rtlObjectType));
      if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - 1))) {
        /* A realloc, which shrinks memory, usually succeeds. */
        /* The probability that this code path is executed is */
        /* probably zero. In case of a failed realloc the     */
        /* data of arr1 is still intact. The code below       */
        /* restores the old value of arr1.                    */
        memmove(&array_pointer[position - arr1->min_position + 1],
            &array_pointer[position - arr1->min_position],
            (arraySize2(position, arr1->max_position) - 1) * sizeof(rtlObjectType));
        array_pointer[position - arr1->min_position].value = result;
        raise_error(MEMORY_ERROR);
        result.genericValue = 0;
      } else {
        arr1 = resized_arr1;
        COUNT3_RTL_ARRAY(arr1_size, arr1_size - 1);
        arr1->max_position--;
        *arr_to = arr1;
      } /* if */
    } /* if */
    logFunction(printf("arrRemove(" FMT_U_MEM " (array[" FMT_D " .. "
                                  FMT_D "]), " FMT_D ") --> "
                                  FMT_U_GEN "\n",
                       (memSizeType) *arr_to,
                       (*arr_to)->min_position,
                       (*arr_to)->max_position, position, result.genericValue););
    return result;
  } /* arrRemove */



/**
 *  Remove the sub-array with 'position' and 'length' from 'arr1'.
 *  @return the removed sub-array.
 *  @exception INDEX_ERROR If 'position' is less than arr_minidx(arr2) or
 *                         greater than arr_maxidx(arr2)
 */
rtlArrayType arrRemoveArray (rtlArrayType *arr_to, intType position, intType length)

  {
    rtlArrayType arr1;
    rtlArrayType resized_arr1;
    rtlObjectType *array_pointer;
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrRemoveArray */
    logFunction(printf("arrRemoveArray(%s" FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "]), " FMT_D
                                       ", " FMT_D ")\n",
                       arr_to == NULL || *arr_to == NULL ?
                           "NULL " : "",
                       arr_to != NULL && *arr_to != NULL ?
                           (memSizeType) *arr_to : (memSizeType) 0,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->min_position : (intType) 1,
                       arr_to != NULL && *arr_to != NULL ?
                           (*arr_to)->max_position : (intType) 0,
                       position, length););
    arr1 = *arr_to;
    if (unlikely(length < 0)) {
      logError(printf("arrRemoveArray(arr1 (array[" FMT_D " .. "
                       FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Length is negative.\n",
                      arr1->min_position, arr1->max_position,
                      position, length););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else if (unlikely(position < arr1->min_position ||
                        position > arr1->max_position)) {
      logError(printf("arrRemoveArray(arr1 (array[" FMT_D " .. "
                       FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Index out of range (" FMT_D " .. " FMT_D ").\n",
                      arr1->min_position, arr1->max_position,
                      position, length, arr1->min_position,
                      arr1->max_position););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else {
      if ((uintType) length > MAX_RTL_ARR_LEN) {
        result_size = MAX_RTL_ARR_LEN;
      } else {
        result_size = (memSizeType) (uintType) (length);
      } /* if */
      if (result_size > arraySize2(position, arr1->max_position)) {
        result_size = arraySize2(position, arr1->max_position);
      } /* if */
      arr1_size = arraySize(arr1);
      if (unlikely((result_size == 0 && arr1->min_position == MIN_MEM_INDEX) ||
                   (arr1_size == result_size && position == MIN_MEM_INDEX))) {
        logError(printf("arrRemoveArray(arr1 (array[" FMT_D " .. "
                        FMT_D "]), " FMT_D ", " FMT_D "): "
                        "Cannot create an empty array with minimum index.\n",
                        arr1->min_position, arr1->max_position,
                        position, length););
        raise_error(RANGE_ERROR);
        return NULL;
      } else if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
        return NULL;
      } else {
        result->min_position = arr1->min_position;
        result->max_position = arrayMaxPos(arr1->min_position, result_size);
        array_pointer = arr1->arr;
        memcpy(result->arr, &array_pointer[arrayIndex(arr1, position)],
               result_size * sizeof(rtlObjectType));
        memmove(&array_pointer[arrayIndex(arr1, position)],
                &array_pointer[arrayIndex(arr1, position) + result_size],
                (arraySize2(position, arr1->max_position) - result_size) * sizeof(rtlObjectType));
        if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - result_size))) {
          /* A realloc, which shrinks memory, usually succeeds. */
          /* The probability that this code path is executed is */
          /* probably zero. In case of a failed realloc the     */
          /* data of arr1 is still intact. The code below       */
          /* restores the old value of arr1.                    */
          memmove(&array_pointer[arrayIndex(arr1, position) + result_size],
                  &array_pointer[arrayIndex(arr1, position)],
                  (arraySize2(position, arr1->max_position) - result_size) * sizeof(rtlObjectType));
          memcpy(&array_pointer[arrayIndex(arr1, position)], result->arr,
                 result_size * sizeof(rtlObjectType));
          FREE_RTL_ARRAY(result, result_size);
          raise_error(MEMORY_ERROR);
          return NULL;
        } else {
          arr1 = resized_arr1;
          COUNT3_RTL_ARRAY(arr1_size, arr1_size - result_size);
          arr1->max_position = arrayMaxPos(arr1->min_position, arr1_size - result_size);
          *arr_to = arr1;
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("arrRemoveArray(" FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "]), " FMT_D ", "
                                       FMT_D ") --> " FMT_U_MEM
                                       " (array[" FMT_D " .. "
                                       FMT_D "])\n",
                       (memSizeType) *arr_to, (*arr_to)->min_position,
                       (*arr_to)->max_position, position, length,
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrRemoveArray */



rtlArrayType arrSort (rtlArrayType arr1, const compareFuncType cmp_func)

  { /* arrSort */
    logFunction(printf("arrSort(" FMT_U_MEM " (array[" FMT_D " .. "
                                FMT_D "]), " FMT_U_MEM ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       (memSizeType) cmp_func););
    rtl_qsort_array(arr1->arr, &arr1->arr[arr1->max_position - arr1->min_position], cmp_func);
    return arr1;
  } /* arrSort */



rtlArrayType arrSortReverse (rtlArrayType arr1, const compareFuncType cmp_func)

  { /* arrSortReverse */
    logFunction(printf("arrSortReverse(" FMT_U_MEM " (array[" FMT_D
                                       " .. " FMT_D "]), " FMT_U_MEM ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       (memSizeType) cmp_func););
    rtl_qsort_array_reverse(arr1->arr, &arr1->arr[arr1->max_position - arr1->min_position], cmp_func);
    return arr1;
  } /* arrSortReverse */



#if ALLOW_RTL_ARRAY_SLICES
/**
 *  Get a sub array from the position 'start' with maximum length 'length'.
 *  This function is used by the compiler to avoid copying array data.
 *  The 'slice' is initialized to refer to the subarr of 'arr1'
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the length is negative.
 */
void arrSubarrSlice (const const_rtlArrayType arr1, intType start, intType length,
    rtlArrayType slice)

  {
    memSizeType arr1_size;

  /* arrSubarrSlice */
    logFunction(printf("arrSubarrSlice(" FMT_U_MEM " (array[" FMT_D " .. "
                                       FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start, length););
    if (unlikely(start < arr1->min_position || length < 0)) {
      logError(printf("arrSubarrSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index or length negative.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
    } else {
      arr1_size = arraySize(arr1);
      if (length != 0 && start <= arr1->max_position && arr1_size >= 1) {
        if (length - 1 > arr1->max_position - start) {
          length = arr1->max_position - start + 1;
        } /* if */
        SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
        slice->min_position = arr1->min_position;
        slice->max_position = arrayMaxPos(arr1->min_position, length);
        slice->arr = &arr1->arr[arrayIndex(arr1, start)];
      } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
        logError(printf("arrSubarrSlice(arr1 (array[" FMT_D " .. "
                        FMT_D "]), " FMT_D ", " FMT_D "): "
                        "Cannot create empty array with minimum index.\n",
                        arr1->min_position, arr1->max_position,
                        start, length););
        raise_error(RANGE_ERROR);
      } else {
        SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
        SET_RTL_ARRAY_SLICE_EMPTY(slice);
        slice->min_position = arr1->min_position;
        slice->max_position = arr1->min_position - 1;
      } /* if */
    } /* if */
    logFunction(printf("arrSubarrSlice --> " FMT_U_MEM " (array[" FMT_D
                                           " .. " FMT_D "])\n",
                       (memSizeType) slice->arr,
                       slice->min_position,
                       slice->max_position););
  } /* arrSubarrSlice */

#endif



/**
 *  Get a sub array from the position 'start' with maximum length 'length'.
 *  @return the sub array from position 'start' with maximum length 'length'.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the length is negative.
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrSubarr (const const_rtlArrayType arr1, intType start, intType length)

  {
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrSubarr */
    logFunction(printf("arrSubarr(" FMT_U_MEM " (array[" FMT_D " .. "
                                  FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start, length););
    if (unlikely(start < arr1->min_position || length < 0)) {
      logError(printf("arrSubarr(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index or length negative.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else {
      arr1_size = arraySize(arr1);
      if (length != 0 && start <= arr1->max_position && arr1_size >= 1) {
        if (length - 1 > arr1->max_position - start) {
          length = arr1->max_position - start + 1;
        } /* if */
        result_size = (memSizeType) (uintType) (length);
        if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
          raise_error(MEMORY_ERROR);
        } else {
          result->min_position = arr1->min_position;
          result->max_position = arrayMaxPos(arr1->min_position, result_size);
          memcpy(result->arr, &arr1->arr[arrayIndex(arr1, start)],
                 (size_t) (result_size * sizeof(rtlObjectType)));
        } /* if */
      } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
        logError(printf("arrSubarr(arr1 (array[" FMT_D " .. "
                        FMT_D "]), " FMT_D ", " FMT_D "): "
                        "Cannot create empty array with minimum index.\n",
                        arr1->min_position, arr1->max_position,
                        start, length););
        raise_error(RANGE_ERROR);
        result = NULL;
      } else {
        emptyRtlArrayType emptyArray;

        if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
          raise_error(MEMORY_ERROR);
        } else {
          emptyArray->min_position = arr1->min_position;
          emptyArray->max_position = arr1->min_position - 1;
        } /* if */
        result = (rtlArrayType) emptyArray;
      } /* if */
    } /* if */
    logFunction(printf("arrSubarr --> " FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrSubarr */



/**
 *  Get a sub array from the position 'start' with maximum length 'length'.
 *  ArrSubarrTemp is used by the compiler if 'arr_temp' is a temporary
 *  value that can be reused.
 *  @return the sub array from position 'start' with maximum length 'length'.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the length is negative.
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrSubarrTemp (rtlArrayType *arr_temp, intType start, intType length)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    memSizeType result_size;
    memSizeType start_idx;
    memSizeType stop_idx;
    rtlArrayType resized_arr1;
    rtlArrayType result;

  /* arrSubarrTemp */
    logFunction(printf("arrSubarrTemp(%s" FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "]), " FMT_D ", "
                                      FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       start, length););
    arr1 = *arr_temp;
    if (unlikely(start < arr1->min_position || length < 0)) {
      logError(printf("arrSubarrTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start less than minimum array index or length negative.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else {
      arr1_size = arraySize(arr1);
      if (length >= 1 && start <= arr1->max_position && arr1_size >= 1) {
        if (length - 1 > arr1->max_position - start) {
          length = arr1->max_position - start + 1;
        } /* if */
        result_size = (memSizeType) (uintType) (length);
        if (result_size == arr1_size) {
          result = arr1;
          *arr_temp = NULL;
        } else {
          if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
            raise_error(MEMORY_ERROR);
          } else {
            result->min_position = arr1->min_position;
            result->max_position = arrayMaxPos(arr1->min_position, result_size);
            start_idx = arrayIndex(arr1, start);
            stop_idx = arrayIndex(arr1, start + (length - 1));
            memcpy(result->arr, &arr1->arr[start_idx],
                   (size_t) (result_size * sizeof(rtlObjectType)));
            memmove(&arr1->arr[start_idx], &arr1->arr[stop_idx + 1],
                    (size_t) ((arr1_size - stop_idx - 1) * sizeof(rtlObjectType)));
            if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - result_size))) {
              /* A realloc, which shrinks memory, usually succeeds. */
              /* The probability that this code path is executed is */
              /* probably zero. In case of a failed realloc the     */
              /* data of arr1 is still intact. The code below puts  */
              /* values from result back to arr.                    */
              memcpy(&arr1->arr[arr1_size - result_size], result->arr,
                     (size_t) (result_size * sizeof(rtlObjectType)));
              FREE_RTL_ARRAY(result, result_size);
              raise_error(MEMORY_ERROR);
              result = NULL;
            } else {
              COUNT3_RTL_ARRAY(arr1_size, arr1_size - result_size);
              resized_arr1->max_position = arrayMaxPos(resized_arr1->min_position,
                                                       arr1_size - result_size);
              *arr_temp = resized_arr1;
            } /* if */
          } /* if */
        } /* if */
      } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
        logError(printf("arrSubarrTemp(arr1 (array[" FMT_D " .. "
                        FMT_D "]), " FMT_D ", " FMT_D "): "
                        "Cannot create empty array with minimum index.\n",
                        arr1->min_position, arr1->max_position,
                        start, length););
        raise_error(RANGE_ERROR);
        result = NULL;
      } else {
        emptyRtlArrayType emptyArray;

        if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
          raise_error(MEMORY_ERROR);
        } else {
          emptyArray->min_position = arr1->min_position;
          emptyArray->max_position = arr1->min_position - 1;
        } /* if */
        result = (rtlArrayType) emptyArray;
      } /* if */
    } /* if */
    logFunction(printf("arrSubarrTemp(" FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "]), " FMT_D
                                      ", " FMT_D ") --> " FMT_U_MEM
                                      " (array[" FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_temp,
                       *arr_temp != NULL ? (*arr_temp)->min_position : 1,
                       *arr_temp != NULL ? (*arr_temp)->max_position : 0,
                       start, length, (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrSubarrTemp */



#if ALLOW_RTL_ARRAY_SLICES
/**
 *  Get a sub array from a 'start' position with a guaranteed 'length'.
 *  This function is used by the compiler to avoid copying array data.
 *  The 'slice' is initialized to refer to the subarr of 'arr1'
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1), or
 *                         the length is negative.
 */
void arrSubarrFixLenSlice (const const_rtlArrayType arr1, intType start, intType length,
    rtlArrayType slice)

  { /* arrSubarrFixLenSlice */
    logFunction(printf("arrSubarrFixLenSlice(" FMT_U_MEM " (array[" FMT_D " .. "
                                       FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start, length););
    if (unlikely(start < arr1->min_position || length < 0 ||
                 start > arr1->max_position ||
                 (uintType) length > arraySize2(start, arr1->max_position))) {
      logError(printf("arrSubarrFixLenSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start outside of array or not length elements after start.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
    } else if (length != 0) {
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      slice->min_position = arr1->min_position;
      slice->max_position = arrayMaxPos(arr1->min_position, length);
      slice->arr = &arr1->arr[arrayIndex(arr1, start)];
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrSubarrFixLenSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(RANGE_ERROR);
    } else {
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      SET_RTL_ARRAY_SLICE_EMPTY(slice);
      slice->min_position = arr1->min_position;
      slice->max_position = arr1->min_position - 1;
    } /* if */
    logFunction(printf("arrSubarrFixLenSlice --> " FMT_U_MEM " (array[" FMT_D
                                           " .. " FMT_D "])\n",
                       (memSizeType) slice->arr,
                       slice->min_position,
                       slice->max_position););
  } /* arrSubarrFixLenSlice */

#endif



/**
 *  Get a sub array from a 'start' position with a guaranteed 'length'.
 *  @return the sub array from the 'start' position with 'length' elements.
 *  @exception INDEX_ERROR The 'length' is negative, or the 'start' position
 *                         is outside of the array, or the sub array from the
 *                         'start' position has less than 'length' elements.
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrSubarrFixLen (const const_rtlArrayType arr1, intType start, intType length)

  {
    memSizeType result_size;
    rtlArrayType result;

  /* arrSubarrFixLen */
    logFunction(printf("arrSubarrFixLen(arr1 (array[" FMT_D " .. "
                       FMT_D "]), " FMT_D ", " FMT_D ")\n",
                       arr1->min_position, arr1->max_position,
                       start, length););
    if (unlikely(start < arr1->min_position || length < 0 ||
                 start > arr1->max_position ||
                 (uintType) length > arraySize2(start, arr1->max_position))) {
      logError(printf("arrSubarrFixLen(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start outside of array or not length elements after start.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (length != 0) {
      result_size = (memSizeType) (uintType) (length);
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        logError(printf("arrSubarrFixLen: ALLOC_RTL_ARRAY() failed.\n"););
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = arr1->min_position;
        result->max_position = arrayMaxPos(arr1->min_position, result_size);
        memcpy(result->arr, &arr1->arr[arrayIndex(arr1, start)],
               (size_t) (result_size * sizeof(rtlObjectType)));
      } /* if */
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrSubarrFixLen(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrSubarrFixLen -->\n"););
    return result;
  } /* arrSubarrFixLen */



/**
 *  Get a sub array from a 'start' position with a guaranteed 'length'.
 *  ArrSubarrFixLenTemp is used by the compiler if 'arr_temp' is a temporary
 *  value that can be reused.
 *  @return the sub array from the 'start' position with 'length' elements.
 *  @exception INDEX_ERROR The 'length' is negative, or the 'start' position
 *                         is outside of the array, or the sub array from the
 *                         'start' position has less than 'length' elements.
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrSubarrFixLenTemp (rtlArrayType *arr_temp, intType start, intType length)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    memSizeType result_size;
    memSizeType start_idx;
    memSizeType stop_idx;
    rtlArrayType resized_arr1;
    rtlArrayType result;

  /* arrSubarrFixLenTemp */
    logFunction(printf("arrSubarrFixLenTemp(%s" FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "]), " FMT_D ", "
                                      FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       start, length););
    arr1 = *arr_temp;
    if (unlikely(start < arr1->min_position || length < 0 ||
                 start > arr1->max_position ||
                 (uintType) length > arraySize2(start, arr1->max_position))) {
      logError(printf("arrSubarrFixLenTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Start outside of array or not length elements after start.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (length != 0) {
      arr1_size = arraySize(arr1);
      result_size = (memSizeType) (uintType) (length);
      if (result_size == arr1_size) {
        result = arr1;
        *arr_temp = NULL;
      } else {
        if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
          raise_error(MEMORY_ERROR);
        } else {
          result->min_position = arr1->min_position;
          result->max_position = arrayMaxPos(arr1->min_position, result_size);
          start_idx = arrayIndex(arr1, start);
          stop_idx = arrayIndex(arr1, start + (length - 1));
          memcpy(result->arr, &arr1->arr[start_idx],
                 (size_t) (result_size * sizeof(rtlObjectType)));
          memmove(&arr1->arr[start_idx], &arr1->arr[stop_idx + 1],
                  (size_t) ((arr1_size - stop_idx - 1) * sizeof(rtlObjectType)));
          if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - result_size))) {
            /* A realloc, which shrinks memory, usually succeeds. */
            /* The probability that this code path is executed is */
            /* probably zero. In case of a failed realloc the     */
            /* data of arr1 is still intact. The code below puts  */
            /* values from result back to arr.                    */
            memcpy(&arr1->arr[arr1_size - result_size], result->arr,
                   (size_t) (result_size * sizeof(rtlObjectType)));
            FREE_RTL_ARRAY(result, result_size);
            raise_error(MEMORY_ERROR);
            result = NULL;
          } else {
            COUNT3_RTL_ARRAY(arr1_size, arr1_size - result_size);
            resized_arr1->max_position = arrayMaxPos(resized_arr1->min_position,
                                                     arr1_size - result_size);
            *arr_temp = resized_arr1;
          } /* if */
        } /* if */
      } /* if */
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrSubarrFixLenTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D ", " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position,
                      start, length););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrSubarrFixLenTemp(" FMT_U_MEM " (array[" FMT_D
                                      " .. " FMT_D "]), " FMT_D
                                      ", " FMT_D ") --> " FMT_U_MEM
                                      " (array[" FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_temp,
                       *arr_temp != NULL ? (*arr_temp)->min_position : 1,
                       *arr_temp != NULL ? (*arr_temp)->max_position : 0,
                       start, length, (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrSubarrFixLenTemp */



#if ALLOW_RTL_ARRAY_SLICES
/**
 *  Get a sub array beginning at the position 'start'.
 *  This function is used by the compiler to avoid copying array data.
 *  The 'slice' is initialized to refer to the tail of 'arr1'
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1).
 */
void arrTailSlice (const const_rtlArrayType arr1, intType start,
    rtlArrayType slice)

  {
    memSizeType arr1_size;
    memSizeType result_size;

  /* arrTailSlice */
    logFunction(printf("arrTailSlice(" FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "]), " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start););
    arr1_size = arraySize(arr1);
    if (unlikely(start < arr1->min_position)) {
      logError(printf("arrTailSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Start less than minIdx(arr1).\n",
                      arr1->min_position, arr1->max_position, start););
      raise_error(INDEX_ERROR);
    } else if (start <= arr1->max_position && arr1_size >= 1) {
      result_size = arraySize2(start, arr1->max_position);
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      slice->min_position = arr1->min_position;
      slice->max_position = arrayMaxPos(arr1->min_position, result_size);
      slice->arr = &arr1->arr[arrayIndex(arr1, start)];
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrTailSlice(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, start););
      raise_error(RANGE_ERROR);
    } else {
      SET_RTL_ARRAY_SLICE_CAPACITY(slice, 0);
      SET_RTL_ARRAY_SLICE_EMPTY(slice);
      slice->min_position = arr1->min_position;
      slice->max_position = arr1->min_position - 1;
    } /* if */
    logFunction(printf("arrTailSlice --> " FMT_U_MEM " (array[" FMT_D
                                          " .. " FMT_D "])\n",
                       (memSizeType) slice->arr,
                       slice->min_position,
                       slice->max_position););
  } /* arrTailSlice */

#endif



/**
 *  Get a sub array beginning at the position 'start'.
 *  @return the sub array beginning at the start position.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrTail (const const_rtlArrayType arr1, intType start)

  {
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType result;

  /* arrTail */
    logFunction(printf("arrTail(" FMT_U_MEM " (array[" FMT_D
                                " .. " FMT_D "]), " FMT_D ")\n",
                       (memSizeType) arr1,
                       arr1 != NULL ? arr1->min_position : (intType) 1,
                       arr1 != NULL ? arr1->max_position : (intType) 0,
                       start););
    arr1_size = arraySize(arr1);
    if (unlikely(start < arr1->min_position)) {
      logError(printf("arrTail(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Start less than minIdx(arr1).\n",
                      arr1->min_position, arr1->max_position, start););
      raise_error(INDEX_ERROR);
      result = NULL;
    } else if (start <= arr1->max_position && arr1_size >= 1) {
      result_size = arraySize2(start, arr1->max_position);
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = arr1->min_position;
        result->max_position = arrayMaxPos(arr1->min_position, result_size);
        memcpy(result->arr, &arr1->arr[arrayIndex(arr1, start)],
               (size_t) (result_size * sizeof(rtlObjectType)));
      } /* if */
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrTail(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, start););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrTail --> " FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrTail */



/**
 *  Get a sub array beginning at the position 'start'.
 *  ArrTailTemp is used by the compiler if 'arr_temp' is a temporary
 *  value that can be reused.
 *  @return the sub array beginning at the start position.
 *  @exception INDEX_ERROR The start position is less than minIdx(arr1).
 *  @exception MEMORY_ERROR Not enough memory to represent the result.
 */
rtlArrayType arrTailTemp (rtlArrayType *arr_temp, intType start)

  {
    rtlArrayType arr1;
    memSizeType arr1_size;
    memSizeType result_size;
    rtlArrayType resized_arr1;
    rtlArrayType result;

  /* arrTailTemp */
    logFunction(printf("arrTailTemp(%s" FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "]), " FMT_D ")\n",
                       arr_temp == NULL || *arr_temp == NULL ?
                           "NULL " : "",
                       arr_temp != NULL && *arr_temp != NULL ?
                           (memSizeType) *arr_temp : (memSizeType) 0,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->min_position : (intType) 1,
                       arr_temp != NULL && *arr_temp != NULL ?
                           (*arr_temp)->max_position : (intType) 0,
                       start););
    arr1 = *arr_temp;
    arr1_size = arraySize(arr1);
    if (start <= arr1->min_position) {
      if (unlikely(start < arr1->min_position)) {
        logError(printf("arrTailTemp(arr1 (array[" FMT_D " .. "
                        FMT_D "]), " FMT_D "): "
                        "Start less than minIdx(arr1).\n",
                        arr1->min_position, arr1->max_position, start););
        raise_error(INDEX_ERROR);
        result = NULL;
      } else {
        result = arr1;
        *arr_temp = NULL;
      } /* if */
    } else if (start <= arr1->max_position && arr1_size >= 1) {
      result_size = arraySize2(start, arr1->max_position);
      if (unlikely(!ALLOC_RTL_ARRAY(result, result_size))) {
        raise_error(MEMORY_ERROR);
      } else {
        result->min_position = arr1->min_position;
        result->max_position = arrayMaxPos(arr1->min_position, result_size);
        memcpy(result->arr, &arr1->arr[arrayIndex(arr1, start)],
               (size_t) (result_size * sizeof(rtlObjectType)));
        if (unlikely(!REALLOC_RTL_ARRAY(resized_arr1, arr1, arr1_size - result_size))) {
          FREE_RTL_ARRAY(result, result_size);
          raise_error(MEMORY_ERROR);
          result = NULL;
        } else {
          COUNT3_RTL_ARRAY(arr1_size, arr1_size - result_size);
          resized_arr1->max_position = start - 1;
          *arr_temp = resized_arr1;
        } /* if */
      } /* if */
    } else if (unlikely(arr1->min_position == MIN_MEM_INDEX)) {
      logError(printf("arrTailTemp(arr1 (array[" FMT_D " .. "
                      FMT_D "]), " FMT_D "): "
                      "Cannot create empty array with minimum index.\n",
                      arr1->min_position, arr1->max_position, start););
      raise_error(RANGE_ERROR);
      result = NULL;
    } else {
      emptyRtlArrayType emptyArray;

      if (unlikely(!ALLOC_EMPTY_RTL_ARRAY(emptyArray))) {
        raise_error(MEMORY_ERROR);
      } else {
        emptyArray->min_position = arr1->min_position;
        emptyArray->max_position = arr1->min_position - 1;
      } /* if */
      result = (rtlArrayType) emptyArray;
    } /* if */
    logFunction(printf("arrTailTemp(" FMT_U_MEM " (array[" FMT_D
                                    " .. " FMT_D "]), " FMT_D
                                    ") --> " FMT_U_MEM " (array["
                                    FMT_D " .. " FMT_D "])\n",
                       (memSizeType) *arr_temp,
                       *arr_temp != NULL ? (*arr_temp)->min_position : 1,
                       *arr_temp != NULL ? (*arr_temp)->max_position : 0,
                       start, (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrTailTemp */



/**
 *  Create array with given 'min' and 'max' positions and 'element'.
 *  The 'min' and 'max' positions of the created array are set and
 *  the array is filled with 'element' values.
 *  @return The new created array.
 *  @exception MEMORY_ERROR The min or max index is not in the
 *             allowed range, or there is not enough memory to
 *             allocate the array.
 *  @exception RANGE_ERROR If min and max indicate that the array
 *             would have a negative number of elements.
 */
rtlArrayType arrTimes (intType minPosition, intType maxPosition,
    const rtlValueUnion element)

  {
    memSizeType size;
    rtlArrayType result;

  /* arrTimes */
    logFunction(printf("arrTimes(" FMT_D ", " FMT_D ", " FMT_D_GEN ")\n",
                       minPosition, maxPosition, element.genericValue););
    result = arrMalloc(minPosition, maxPosition);
    if (result != NULL) {
      size = arraySize2(minPosition, maxPosition);
      memsetValue(result->arr, element, size);
    } /* if */
    logFunction(printf("arrTimes --> " FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrTimes */



rtlArrayType arrTimes0 (intType minPosition, intType maxPosition)

  {
    rtlValueUnion element;
    memSizeType size;
    rtlArrayType result;

  /* arrTimes0 */
    logFunction(printf("arrTimes0(" FMT_D ", " FMT_D ")\n",
                       minPosition, maxPosition););
    element.intValue = 0;
    result = arrMalloc(minPosition, maxPosition);
    if (result != NULL) {
      size = arraySize2(minPosition, maxPosition);
      memsetValue(result->arr, element, size);
    } /* if */
    logFunction(printf("arrTimes0 --> " FMT_U_MEM " (array[" FMT_D
                                     " .. " FMT_D "])\n",
                       (memSizeType) result,
                       result != NULL ?
                           result->min_position : (intType) 1,
                       result != NULL ?
                           result->max_position : (intType) 0););
    return result;
  } /* arrTimes0 */
