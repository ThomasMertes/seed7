/********************************************************************/
/*                                                                  */
/*  tim_rtl.c     Time access using the C capabilities.             */
/*  Copyright (C) 1989 - 2015, 2018, 2020, 2023  Thomas Mertes      */
/*  Copyright (C) 2025, 2026  Thomas Mertes                         */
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
/*  File: seed7/src/tim_rtl.c                                       */
/*  Changes: 2009, 2010, 2011, 2013 - 2015, 2018  Thomas Mertes     */
/*  Changes: 2020, 2023, 2025, 2026  Thomas Mertes                  */
/*  Content: Time access using the C capabilities.                  */
/*                                                                  */
/********************************************************************/

#define LOG_FUNCTIONS 0
#define VERBOSE_EXCEPTIONS 0

#include "version.h"

#include "stdlib.h"
#include "stdio.h"
#include "time.h"
#include "string.h"
#include "errno.h"
#include "ctype.h"

#include "common.h"
#include "big_drv.h"
#include "tim_drv.h"
#include "rtl_err.h"

#undef EXTERN
#define EXTERN
#include "tim_rtl.h"


#if TIME_T_SIZE == 32
#if TIME_T_SIGNED
#define STRUCT_TM_MIN_YEAR 1902
#else
#define STRUCT_TM_MIN_YEAR 1970
#endif
#define STRUCT_TM_MAX_YEAR 2037
#elif TIME_T_SIZE == 64
#define STRUCT_TM_MIN_YEAR INT_SUFFIX(-2147481748)
#define STRUCT_TM_MAX_YEAR  INT_SUFFIX(2147485547)
#endif

#define SECONDS_PER_DAY 86400
#define SECONDS_PER_YEAR (SECONDS_PER_DAY * 365)
/* Days between 0-01-01 and 1900-01-01 */
#define DAYS_FROM_0_TO_1900 693595
/* Days between 0-01-01 and 1970-01-01 */
#define DAYS_FROM_0_TO_1970 719162
#define MINIMUM_TIMESTAMP_YEAR INT_SUFFIX(-292277022657)
#define MAXIMUM_TIMESTAMP_YEAR  INT_SUFFIX(292277026596)

#define isLeapYear(year) (((year) % 4 == 0 && (year) % 100 != 0) || (year) % 400 == 0)

static const int monthDays[2][12] = {
    {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31},
    {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}};

static const time_t yearDays[2][13] = {
    {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 366},
    {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335, 367}};



/**
 *  Convert a broken down time in '*timeptr' to a timestamp.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  The date/time in '*timeptr' is not checked for correctness.
 *  @return the timestamp that corresponds to the time.
 */
time_t unchecked_mkutc (struct tm *timeptr)

  {
    int real_year;
    int leap_year;
    int year_before;
    time_t timestamp;

  /* unchecked_mkutc */
    logFunction(printf("unchecked_mkutc([%d, %d, %d, %d, %d, %d])\n",
                       timeptr->tm_year, timeptr->tm_mon, timeptr->tm_mday,
                       timeptr->tm_hour, timeptr->tm_min, timeptr->tm_sec););
    real_year = 1900 + timeptr->tm_year;
    leap_year = isLeapYear(real_year);
    year_before = real_year - 1;
    if (year_before < 0) {
      /* Year_before is divided and truncated towards minus infinite. */
      /* This is done with: quotient = (dividend + 1) / divisor - 1;  */
      timestamp = (time_t) year_before * 365 +
                  ((time_t) real_year / 4 - 1) -
                  ((time_t) real_year / 100 - 1) +
                  ((time_t) real_year / 400 - 1);
    } else {
      timestamp = (time_t) year_before * 365 +
                  (time_t) year_before / 4 -
                  (time_t) year_before / 100 +
                  (time_t) year_before / 400;
    } /* if */
    timestamp = (((timestamp -
                (time_t) DAYS_FROM_0_TO_1970 +
                yearDays[leap_year][timeptr->tm_mon] +
                (time_t) timeptr->tm_mday - 1) * 24 +
                (time_t) timeptr->tm_hour) * 60 +
                (time_t) timeptr->tm_min) * 60 +
                (time_t) timeptr->tm_sec;
    logFunction(printf("unchecked_mkutc --> " FMT_T "\n", timestamp););
    return timestamp;
  } /* unchecked_mkutc */



/**
 *  Convert a timestamp into a time from the local time zone.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @param timestamp Unix timestamp to be converted.
 *  @return the local time that corresponds to the timestamp.
 */
void timFromOsTimestamp (time_t timestamp,
    intType *year, intType *month, intType *day, intType *hour,
    intType *minute, intType *second, intType *micro_sec, intType *timeZone,
    boolType *isDst)

  {
#if defined USE_LOCALTIME_R || defined USE_LOCALTIME_S
    struct tm tm_result;
#endif
    struct tm *local_time;

  /* timFromOsTimestamp */
    logFunction(printf("timFromOsTimestamp(" FMT_T ")\n", timestamp););
#if defined USE_LOCALTIME_R
    local_time = localtime_r(&timestamp, &tm_result);
#elif defined USE_LOCALTIME_S
    if (localtime_s(&tm_result, &timestamp) != 0) {
      local_time = NULL;
    } else {
      local_time = &tm_result;
    } /* if */
#else
    local_time = localtime(&timestamp);
#endif
    if (unlikely(local_time == NULL)) {
      logError(printf("timFromOsTimestamp(" FMT_T "): "
                      "One of localtime/localtime_r/localtime_s failed:\n"
                      "errno=%d\nerror: %s\n",
                      timestamp, errno, strerror(errno)););
      raise_error(RANGE_ERROR);
    } else {
      *year      = local_time->tm_year + 1900;
      *month     = local_time->tm_mon + 1;
      *day       = local_time->tm_mday;
      *hour      = local_time->tm_hour;
      *minute    = local_time->tm_min;
      *second    = local_time->tm_sec;
      *micro_sec = 0;
      *timeZone  = ((intType) unchecked_mkutc(local_time) - (intType) timestamp) / 60;
      /* Correct timeZone values that are outside the allowed range.   */
      /* Under Linux this never happens, but Windows has this problem. */
      if (unlikely(*timeZone < -12 * 60)) {
        *timeZone += 24 * 60;
        if (*day < monthDays[isLeapYear(*year)][*month - 1]) {
          (*day)++;
        } else if (*month < 12) {
          (*month)++;
          *day = 1;
        } else {
          (*year)++;
          *month = 1;
          *day = 1;
        } /* if */
      } else if (unlikely(*timeZone > 14 * 60)) {
        *timeZone -= 24 * 60;
        if (*day > 1) {
          (*day)--;
        } else if (*month > 1) {
          (*month)--;
          *day = monthDays[isLeapYear(*year)][*month - 1];
        } else {
          (*year)--;
          *month = 12;
          *day = 31;
        } /* if */
      } /* if */
      *isDst     = local_time->tm_isdst > 0;
    } /* if */
    logFunction(printf("timFromOsTimestamp(" FMT_T ", "
                       F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "." F_D(06) " "
                       FMT_D " %d) -->\n",
                       timestamp, *year, *month, *day, *hour, *minute, *second,
                       *micro_sec, *timeZone, *isDst););
  } /* timFromOsTimestamp */



#if TIME_T_SIZE == INTTYPE_SIZE && TIME_T_SIGNED && LOCALTIME_WORKS_SIGNED
/**
 *  Convert a timestamp into a time from the local time zone.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @param timestamp Unix timestamp to be converted.
 *  @return the local time that corresponds to the timestamp.
 */
void timFromTimestamp (intType timestamp,
    intType *year, intType *month, intType *day, intType *hour,
    intType *minute, intType *second, intType *micro_sec, intType *timeZone,
    boolType *isDst)

  { /* timFromTimestamp */
    logFunction(printf("timFromTimestamp(" FMT_D ")\n", timestamp););
    timFromOsTimestamp((time_t) timestamp, year, month, day,
                       hour, minute, second, micro_sec,
                       timeZone, isDst);
    logFunction(printf("timFromTimestamp(" FMT_D ", "
                       F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "." F_D(06) " "
                       FMT_D " %d) -->\n",
                       timestamp, *year, *month, *day, *hour, *minute, *second,
                       *micro_sec, *timeZone, *isDst););
  } /* timFromTimestamp */

#else



/**
 *  Convert a timestamp into a time from the local time zone.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @param timestamp Unix timestamp to be converted.
 *  @return the local time that corresponds to the timestamp.
 */
static void timFromIntTimestamp (intType timestamp,
    intType *year, intType *month, intType *day, intType *hour,
    intType *minute, intType *second, intType *micro_sec, intType *timeZone,
    boolType *isDst)

  {
    int monthLength;

  /* timFromIntTimestamp */
    logFunction(printf("timFromIntTimestamp(" FMT_D ")\n", timestamp););
    *micro_sec = 0;
    timUtcFromTimestamp((timeStampType) timestamp,
        year, month, day, hour, minute, second);
    timSetLocalTZ(*year, *month, *day, *hour, *minute, *second, timeZone, isDst);
    *minute += *timeZone;
    if (*minute >= 0) {
      *hour += *minute / 60;
      *minute = *minute % 60;
    } else {
      *hour += (*minute + 1) / 60 - 1;
      *minute = *minute % 60;
      if (*minute != 0) {
        *minute += 60;
      } /* if */
    } /* if */
    if (*hour >= 0) {
      *day += *hour / 24;
      *hour = *hour % 24;
    } else {
      *day += (*hour + 1) / 24 - 1;
      *hour = *hour % 24;
      if (*hour != 0) {
        *hour += 24;
      } /* if */
    } /* if */
    monthLength = monthDays[isLeapYear(*year)][*month - 1];
    while (*day > monthLength) {
      *day -= monthLength;
      if (*month < 12) {
        (*month)++;
      } else {
        *month = 1;
        (*year)++;
      } /* if */
      monthLength = monthDays[isLeapYear(*year)][*month - 1];
    } /* while */
    while (*day < 1) {
      if (*month > 1) {
        (*month)--;
      } else {
        *month = 12;
        (*year)--;
      } /* if */
      *day += monthDays[isLeapYear(*year)][*month - 1];
    } /* while */
    logFunction(printf("timFromIntTimestamp(" FMT_D ", "
                       F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "." F_D(06) " "
                       FMT_D " %d) -->\n",
                       timestamp, *year, *month, *day, *hour, *minute, *second,
                       *micro_sec, *timeZone, *isDst););
  } /* timFromIntTimestamp */



/**
 *  Convert a timestamp into a time from the local time zone.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @param timestamp Unix timestamp to be converted.
 *  @return the local time that corresponds to the timestamp.
 */
void timFromTimestamp (intType timestamp,
    intType *year, intType *month, intType *day, intType *hour,
    intType *minute, intType *second, intType *micro_sec, intType *timeZone,
    boolType *isDst)

  { /* timFromTimestamp */
    logFunction(printf("timFromTimestamp(" FMT_D ")\n", timestamp););
    if (timestamp < TIME_T_MIN || timestamp > TIME_T_MAX ||
        (!LOCALTIME_WORKS_SIGNED && timestamp < 0)) {
      timFromIntTimestamp(timestamp, year, month, day,
                          hour, minute, second, micro_sec,
                          timeZone, isDst);
    } else {
      timFromOsTimestamp((time_t) timestamp, year, month, day,
                         hour, minute, second, micro_sec,
                         timeZone, isDst);
    } /* if */
    logFunction(printf("timFromTimestamp(" FMT_D ", "
                       F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "." F_D(06) " "
                       FMT_D " %d) -->\n",
                       timestamp, *year, *month, *day, *hour, *minute, *second,
                       *micro_sec, *timeZone, *isDst););
  } /* timFromTimestamp */
#endif



/**
 *  Convert a timestamp into an UTC time.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @param timestamp Unix timestamp to be converted.
 */
void timUtcFromTimestamp (timeStampType timestamp,
    intType *year, intType *month, intType *day,
    intType *hour, intType *minute, intType *second)

  {
    int64Type daysSince1970_01_01;
    int64Type currentYear;
    int64Type previousYear;
    int64Type dayJan1;
    int64Type yearDay;
    int32Type secondsSinceMidnight;
    int leapYear;
    int monthIdx;

  /* timUtcFromTimestamp */
    logFunction(printf("timUtcFromTimestamp(" FMT_D64 ")\n", timestamp););
    if (timestamp < 0) {
      daysSince1970_01_01 = (timestamp + 1) / SECONDS_PER_DAY - 1;
      secondsSinceMidnight = (int32Type) (timestamp - daysSince1970_01_01 * SECONDS_PER_DAY);
      currentYear = 1969 + timestamp / SECONDS_PER_YEAR;
      do {
        previousYear = currentYear - 1;
        if (previousYear < 0) {
          /* previousYear is divided and truncated towards minus infinite. */
          /* This is done with: quotient = (dividend + 1) / divisor - 1; */
          dayJan1 = previousYear * 365 +
                    (currentYear / 4 - 1) -
                    (currentYear / 100 - 1) +
                    (currentYear / 400 - 1) -
                    DAYS_FROM_0_TO_1970;
        } else {
          dayJan1 = previousYear * 365 +
                    previousYear / 4 -
                    previousYear / 100 +
                    previousYear / 400 -
                    DAYS_FROM_0_TO_1970;
        } /* if */
        yearDay = daysSince1970_01_01 - dayJan1;
        leapYear = isLeapYear(currentYear);
        if (yearDay >= (leapYear ? 366 : 365)) {
          /* Add at least one year. Underestimate the added number */
          /* of years, by assuming that every year is a leap year. */
          currentYear += (yearDay - (leapYear ? 366 : 365)) / 366 + 1;
        } /* if */
      } while (yearDay >= (leapYear ? 366 : 365));
    } else {
      daysSince1970_01_01 = timestamp / SECONDS_PER_DAY;
      secondsSinceMidnight = (int32Type) (timestamp % SECONDS_PER_DAY);
      currentYear = 1970 + timestamp / SECONDS_PER_YEAR;
      do {
        previousYear = currentYear - 1;
        dayJan1 = previousYear * 365 +
                  previousYear / 4 -
                  previousYear / 100 +
                  previousYear / 400 -
                  DAYS_FROM_0_TO_1970;
        yearDay = daysSince1970_01_01 - dayJan1;
        if (yearDay < 0) {
          /* Subtract at least one year. Underestimate the subtracted     */
          /* number of years, by assuming that every year is a leap year. */
          currentYear -= (-yearDay - 1) / 366 + 1;
        } /* if */
      } while (yearDay < 0);
    } /* if */
    leapYear = isLeapYear(currentYear);
    for (monthIdx = 0; monthIdx < 12 && yearDay >= yearDays[leapYear][monthIdx]; monthIdx++) ;
    *year = currentYear;
    *month = monthIdx;
    *day = yearDay - (int64Type) yearDays[leapYear][monthIdx - 1] + 1;
    *hour = secondsSinceMidnight / 3600;
    *minute = (secondsSinceMidnight / 60) % 60;
    *second = secondsSinceMidnight % 60;
    logFunction(printf("timUtcFromTimestamp -> "
                       F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) "\n",
                       *year, *month, *day, *hour, *minute, *second););
  } /* timUtcFromTimestamp */



/**
 *  Convert a time with timeZone to a timestamp.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @return the timestamp that corresponds to the time, or
 *          TIMESTAMPTYPE_MIN if a value is not in the allowed range.
 */
timeStampType timToTimestamp (intType year, intType month, intType day,
    intType hour, intType minute, intType second, intType timeZone)

  {
    int leapYear;
    timeStampType previousYear;
    timeStampType timestamp;

  /* timToTimestamp */
    logFunction(printf("timToTimestamp(" F_D(04) "-" F_D(02) "-" F_D(02) " "
                                         F_D(02) ":" F_D(02) ":" F_D(02) " "
                                         FMT_D ")\n",
                       year, month, day, hour, minute, second, timeZone););
    leapYear = isLeapYear(year);
    if (unlikely(year <= MINIMUM_TIMESTAMP_YEAR ||
                 year >= MAXIMUM_TIMESTAMP_YEAR ||
                 month < 1 || month > 12 || day < 1 ||
                 day > monthDays[leapYear][month - 1] ||
                 hour < 0 || hour >= 24 ||
                 minute < 0 || minute >= 60 ||
                 second < 0 || second >= 60)) {
      logError(printf("timToTimestamp(" F_D(04) "-" F_D(02) "-" F_D(02) " "
                                        F_D(02) ":" F_D(02) ":" F_D(02) " "
                                        FMT_D "): Not in allowed range.\n",
                       year, month, day, hour, minute, second, timeZone););
      timestamp = TIMESTAMPTYPE_MIN;
    } else {
      previousYear = (timeStampType) year - 1;
      if (previousYear < 0) {
        /* previousYear is divided and truncated towards minus infinite. */
        /* This is done with: quotient = (dividend + 1) / divisor - 1;  */
        timestamp = previousYear * 365 +
                    ((timeStampType) year / 4 - 1) -
                    ((timeStampType) year / 100 - 1) +
                    ((timeStampType) year / 400 - 1);
      } else {
        timestamp = previousYear * 365 +
                    previousYear / 4 -
                    previousYear / 100 +
                    previousYear / 400;
        /* printf("timestamp: " FMT_D64 "\n", timestamp - DAYS_FROM_0_TO_1970); */
      } /* if */
      timestamp = (((timestamp -
                  (timeStampType) DAYS_FROM_0_TO_1970 +
                  yearDays[leapYear][month - 1] +
                  (timeStampType) day - 1) * 24 +
                  (timeStampType) hour) * 60 +
                  (timeStampType) minute) * 60 +
                  (timeStampType) second;
      if (unlikely(timeZone < -1500 || timeZone > 1500)) {
        logError(printf("timToTimestamp("
                        F_D(04) "-" F_D(02) "-" F_D(02) " "
                        F_D(02) ":" F_D(02) ":" F_D(02) " " FMT_D
                        "): timeZone not in allowed range.\n",
                        year, month, day, hour, minute, second, timeZone););
        timestamp = TIMESTAMPTYPE_MIN;
      } else {
        timestamp -= (timeStampType) timeZone * 60;
      } /* if */
    } /* if */
    logFunction(printf("timToTimestamp --> " FMT_D64 "\n", timestamp););
    return timestamp;
  } /* timToTimestamp */



#if TIME_T_SIZE != TIMESTAMPTYPE_SIZE || !TIME_T_SIGNED
/**
 *  Convert a time with timeZone to a timestamp.
 *  The timestamp is expressed in seconds since the Unix Epoch.
 *  The Unix Epoch (1970-01-01 00:00:00 UTC) corresponds to 0.
 *  @return the timestamp that corresponds to the time, or
 *          TIME_T_ERROR if a value is not in the allowed range.
 */
time_t timToOsTimestamp (intType year, intType month, intType day,
    intType hour, intType minute, intType second, intType timeZone)

  {
    timeStampType timestamp;
    time_t osTimestamp;

  /* timToOsTimestamp */
    logFunction(printf("timToOsTimestamp(" F_D(04) "-" F_D(02) "-" F_D(02) " "
                                           F_D(02) ":" F_D(02) ":" F_D(02) " "
                                           FMT_D ")\n",
                       year, month, day, hour, minute, second, timeZone););
    timestamp = timToTimestamp(year, month, day, hour, minute, second,
                               timeZone);
    if (unlikely(timestamp == TIMESTAMPTYPE_MIN || !inTimeTRange(timestamp))) {
      osTimestamp = TIME_T_ERROR;
    } else {
      osTimestamp = (time_t) timestamp;
    } /* if */
    logFunction(printf("timToOsTimestamp --> " FMT_T "\n", osTimestamp););
    return osTimestamp;
  } /* timToOsTimestamp */
#endif



#if defined MKTIME_NORMALIZES_SPRING_GAP && MKTIME_NORMALIZES_SPRING_GAP == 0
static boolType inForwardDstJump (time_t dst_utc_time, intType day,
    intType hour, intType minute)

  {
#if defined USE_LOCALTIME_R || defined USE_LOCALTIME_S
    struct tm tm_result;
#endif
    struct tm *check_tm;
    boolType isInForwardDstJump;

  /* inForwardDstJump */
    logFunction(printf("inForwardDstJump(" FMT_T ", "
                       FMT_D ", " FMT_D ", " FMT_D ")\n",
                       dst_utc_time, day, hour, minute););
    /* MSVC/UCRT mktime() with tm_isdst == 1 does not normalize */
    /* non-existent wall-clock times during a spring-forward    */
    /* DST jump. Verify by round-tripping through localtime.    */
#if defined USE_LOCALTIME_R
    check_tm = localtime_r(&dst_utc_time, &tm_result);
#elif defined USE_LOCALTIME_S
    if (localtime_s(&tm_result, &dst_utc_time) != 0) {
      check_tm = NULL;
    } else {
      check_tm = &tm_result;
    } /* if */
#else
    check_tm = localtime(&dst_utc_time);
#endif
    if (unlikely(check_tm == NULL ||
                 check_tm->tm_mday != day ||
                 check_tm->tm_hour != hour ||
                 check_tm->tm_min  != minute)) {
      /* Non-existent wall-clock time during spring-forward DST jump */
      isInForwardDstJump = TRUE;
    } else {
      /* Unambiguous DST (summer time) */
      isInForwardDstJump = FALSE;
    } /* if */
    logFunction(printf("inForwardDstJump --> %d\n",
                       isInForwardDstJump););
    return isInForwardDstJump;
  } /* inForwardDstJump */

#else

#define inForwardDstJump(dst_utc_time, day, hour, minute) FALSE

#endif



/**
 *  Sets timeZone and daylightSavingTime for a given time.
 *  @return the time in the local time zone.
 *  @exception RANGE_ERROR If 'year', 'month', 'day', 'hour', 'minute'
 *                         or 'second' is not in the allowed range.
 */
void timSetLocalTZ (intType year, intType month, intType day, intType hour,
    intType minute, intType second, intType *timeZone, boolType *isDst)

  {
    timeStampType timestamp;
    struct tm std_local_tm;
    struct tm dst_local_tm;
    time_t std_utc_time;
    time_t dst_utc_time;

  /* timSetLocalTZ */
    logFunction(printf("timSetLocalTZ(" F_D(04) "-" F_D(02) "-" F_D(02) " "
                                        F_D(02) ":" F_D(02) ":" F_D(02) ")\n",
                       year, month, day, hour, minute, second););
    timestamp = timToTimestamp(year, month, day, hour, minute, second, 0);
    logMessage(printf("timSetLocalTZ: timestamp: " FMT_D64 "\n", timestamp););
    if (unlikely(timestamp == TIMESTAMPTYPE_MIN)) {
      logError(printf("timSetLocalTZ: Time " F_D(04) "-" F_D(02) "-" F_D(02) " "
                                             F_D(02) ":" F_D(02) ":" F_D(02)
                      " not in allowed range.\n",
                      year, month, day, hour, minute, second););
      raise_error(RANGE_ERROR);
    } else if (unlikely(year < STRUCT_TM_MIN_YEAR ||
                        year > STRUCT_TM_MAX_YEAR)) {
      logError(printf("timSetLocalTZ: Time " F_D(04) "-" F_D(02) "-" F_D(02) " "
                                             F_D(02) ":" F_D(02) ":" F_D(02)
                      ": Year not in allowed range.\n",
                      year, month, day, hour, minute, second););
      raise_error(RANGE_ERROR);
    } else {
      memset(&std_local_tm, 0, sizeof(struct tm));
      std_local_tm.tm_year  = (int) (year - 1900);
      std_local_tm.tm_mon   = (int) (month - 1);
      std_local_tm.tm_mday  = (int) day;
      std_local_tm.tm_hour  = (int) hour;
      std_local_tm.tm_min   = (int) minute;
      std_local_tm.tm_sec   = (int) second;
      std_local_tm.tm_isdst = 0;
      errno = 0;
      std_utc_time = mktime(&std_local_tm);
      if (unlikely(std_utc_time == (time_t) -1 && errno != 0)) {
        logError(printf("timSetLocalTZ("
                        F_D(04) "-" F_D(02) "-" F_D(02) " "
                        F_D(02) ":" F_D(02) ":" F_D(02)
                        "): mktime() with tm_isdst == 0 failed:\n"
                        "errno=%d\nerror: %s\n",
                        year, month, day, hour, minute, second,
                        errno, strerror(errno)););
        raise_error(RANGE_ERROR);
      } else {
        logMessage(printf("timSetLocalTZ: std mktime() result " FMT_T
                          ", %02d:%02d:%02d%s\n",
                          std_utc_time, std_local_tm.tm_hour,
                          std_local_tm.tm_min, std_local_tm.tm_sec,
                          std_local_tm.tm_isdst > 0 ? " (DST)" : ""););
        if (std_local_tm.tm_mday == day &&
            std_local_tm.tm_hour == hour &&
            std_local_tm.tm_min  == minute) {
          /* Normal time, no-DST zone, or autumn overlap (prefers standard time) */
          *isDst = std_local_tm.tm_isdst > 0;
          *timeZone = (intType) ((timestamp - (timeStampType) std_utc_time) / 60);
        } else {
          memset(&dst_local_tm, 0, sizeof(struct tm));
          dst_local_tm.tm_year  = (int) (year - 1900);
          dst_local_tm.tm_mon   = (int) (month - 1);
          dst_local_tm.tm_mday  = (int) day;
          dst_local_tm.tm_hour  = (int) hour;
          dst_local_tm.tm_min   = (int) minute;
          dst_local_tm.tm_sec   = (int) second;
          dst_local_tm.tm_isdst = 1;
          errno = 0;
          dst_utc_time = mktime(&dst_local_tm);
          if (unlikely(dst_utc_time == (time_t) -1 && errno != 0)) {
            logError(printf("timSetLocalTZ("
                            F_D(04) "-" F_D(02) "-" F_D(02) " "
                            F_D(02) ":" F_D(02) ":" F_D(02)
                            "): mktime() with tm_isdst == 1 failed:\n"
                            "errno=%d\nerror: %s\n",
                            year, month, day, hour, minute, second,
                            errno, strerror(errno)););
            raise_error(RANGE_ERROR);
          } else {
            logMessage(printf("timSetLocalTZ: dst mktime() result " FMT_T
                              ", %02d:%02d:%02d%s\n",
                              dst_utc_time, dst_local_tm.tm_hour,
                              dst_local_tm.tm_min, dst_local_tm.tm_sec,
                              dst_local_tm.tm_isdst > 0 ? " (DST)" : ""););
            if (dst_local_tm.tm_mday == day &&
                dst_local_tm.tm_hour == hour &&
                dst_local_tm.tm_min  == minute &&
                !inForwardDstJump(dst_utc_time, day, hour, minute)) {
              /* Unambiguous DST (summer time) */
              *isDst = dst_local_tm.tm_isdst > 0;
              *timeZone = (intType) ((timestamp - (timeStampType) dst_utc_time) / 60);
            } else {
              /* Non-existent wall-clock time during spring-forward DST jump */
              logError(printf("timSetLocalTZ("
                              F_D(04) "-" F_D(02) "-" F_D(02) " "
                              F_D(02) ":" F_D(02) ":" F_D(02) "): "
                              "The corresponding local time does not exist.\n",
                              year, month, day, hour, minute, second););
              raise_error(RANGE_ERROR);
            } /* if */
          } /* if */
        } /* if */
      } /* if */
    } /* if */
    logFunction(printf("timSetLocalTZ(" F_D(04) "-" F_D(02) "-" F_D(02) " "
                       F_D(02) ":" F_D(02) ":" F_D(02) " " FMT_D " %d) -->\n",
                       year, month, day, hour, minute, second,
                       *timeZone, *isDst););
  } /* timSetLocalTZ */



/**
 *  Assign year, month and day from the number of days since 1900-01-01.
 *  This functions works correctly for the whole range of daysSince1900_01_01.
 */
void dateFromDaysSince1900 (int32Type daysSince1900_01_01,
    intType *year, intType *month, intType *day)

  {
    int32Type currentYear;
    int32Type previousYear;
    int32Type dayJan1;
    int32Type yearDay;
    int leapYear;
    int monthIdx;

  /* dateFromDaysSince1900 */
    logFunction(printf("dateFromDaysSince1900(" FMT_D32 ")\n", daysSince1900_01_01););
    if (daysSince1900_01_01 < 0) {
      currentYear = 1899 + daysSince1900_01_01 / 365;
      do {
        previousYear = currentYear - 1;
        if (previousYear < 0) {
          /* previousYear is divided and truncated towards minus infinite. */
          /* This is done with: quotient = (dividend + 1) / divisor - 1; */
          dayJan1 = previousYear * 365 +
                    (currentYear / 4 - 1) -
                    (currentYear / 100 - 1) +
                    (currentYear / 400 - 1) -
                    DAYS_FROM_0_TO_1900;
        } else {
          dayJan1 = previousYear * 365 +
                    previousYear / 4 -
                    previousYear / 100 +
                    previousYear / 400 -
                    DAYS_FROM_0_TO_1900;
        } /* if */
        yearDay = daysSince1900_01_01 - dayJan1;
        leapYear = isLeapYear(currentYear);
        if (yearDay >= (leapYear ? 366 : 365)) {
          /* Add at least one year. Underestimate the added number */
          /* of years, by assuming that every year is a leap year. */
          currentYear += (yearDay - (leapYear ? 366 : 365)) / 366 + 1;
        } /* if */
      } while (yearDay >= (leapYear ? 366 : 365));
    } else {
      currentYear = 1900 + daysSince1900_01_01 / 365;
      do {
        previousYear = currentYear - 1;
        dayJan1 = previousYear * 365 +
                  previousYear / 4 -
                  previousYear / 100 +
                  previousYear / 400 -
                  DAYS_FROM_0_TO_1900;
        yearDay = daysSince1900_01_01 - dayJan1;
        if (yearDay < 0) {
          /* Subtract at least one year. Underestimate the subtracted     */
          /* number of years, by assuming that every year is a leap year. */
          currentYear -= (-yearDay - 1) / 366 + 1;
        } /* if */
      } while (yearDay < 0);
    } /* if */
    leapYear = isLeapYear(currentYear);
    for (monthIdx = 0; monthIdx < 12 && yearDay >= yearDays[leapYear][monthIdx]; monthIdx++) ;
    *year = currentYear;
    *month = monthIdx;
    *day = yearDay - (int32Type) yearDays[leapYear][monthIdx - 1] + 1;
    logFunction(printf("dateFromDaysSince1900 -> " F_D(04) "-" F_D(02) "-" F_D(02) "\n",
                       *year, *month, *day););
  } /* dateFromDaysSince1900 */



boolType dateIsOkay (intType year, intType month, intType day)

  {
    boolType isOkay;

  /* dateIsOkay */
    isOkay = month >= 1 && month <= 12 && day >= 1 &&
             day <= monthDays[isLeapYear(year)][month - 1];
    logFunction(printf("dateIsOkay(" F_D(04) "-" F_D(02) "-" F_D(02) ") --> %d\n",
                       year, month, day, isOkay););
    return isOkay;
  } /* dateIsOkay */



static int getOneOrTwoDigitDecimal (const_cstriType *striPtr)

  {
    const_cstriType stri;
    int number;

  /* getOneOrTwoDigitDecimal */
    stri = *striPtr;
    if (isdigit((unsigned char) (stri)[1])) {
      number = 10 * ((stri)[0] - '0') + ((stri)[1] - '0');
      *striPtr += 2;
    } else {
      number = (stri)[0] - '0';
      (*striPtr)++;
    } /* if */
    return number;
  } /* getOneOrTwoDigitDecimal */



/**
 *  Assign date and time from a string with the given 'isoDate'.
 *  Possible formats for 'isoDate' are "yyyy-mm-dd hh:mm:ss.uuuuuu",
 *  "yyyy-mm-dd hh:mm:ss", "yyyy-mm-dd hh:mm", "yyyy-mm-dd hh",
 *  "yyyy-mm-dd", "yyyy-mm", "hh:mm:ss.uuuuuu", "hh:mm:ss" and "hh:mm".
 *  Formats with fewer decimal places like "y-m-d h:m:s.u" are
 *  supported as well.
 *  @param isoDate String with an ISO date/time.
 */
boolType assignTime (const_cstriType isoDate, intType *year, intType *month,
    intType *day, intType *hour, intType *minute, intType *second,
    intType *microSecond, boolType *isTime)

  {
    const_cstriType stri;
    const_cstriType numStri;
    boolType negative;
    memSizeType numDigits;
    char decimalBuffer[DECIMAL_DIGITS_IN_INTTYPE + NULL_TERMINATION_LEN];
    boolType roundUp = FALSE;
    intType yearNum = 0;
    intType monthNum = 1;
    intType dayNum = 1;
    intType hourNum = 0;
    intType minuteNum = 0;
    intType secondNum = 0;
    intType microSecondNum = 0;
    boolType okay;

  /* assignTime */
    logFunction(printf("assignTime(\"%s\", *)\n", isoDate););
    stri = isoDate;
    negative = stri[0] == '-';
    if (negative) {
      stri++;
    } /* if */
    numStri = stri;
    stri += strspn(stri, "0123456789");
    numDigits = (memSizeType) (stri - numStri);
    if (numDigits == 0 || numDigits > DECIMAL_DIGITS_IN_INTTYPE) {
      okay = FALSE;
    } else if (stri[0] == '-' && isdigit((unsigned char) stri[1])) {
      *isTime = FALSE;
      memcpy(decimalBuffer, numStri, numDigits);
      decimalBuffer[numDigits] = '\0';
      okay = sscanf(decimalBuffer, FMT_D, &yearNum) == 1;
      if (okay) {
        if (negative) {
          yearNum = -yearNum;
        } /* if */
        stri++;
        monthNum = getOneOrTwoDigitDecimal(&stri);
        if (stri[0] == '-' && isdigit((unsigned char) stri[1])) {
          stri++;
          dayNum = getOneOrTwoDigitDecimal(&stri);
          if (stri[0] == ' ' && isdigit((unsigned char) stri[1])) {
            stri++;
            hourNum = getOneOrTwoDigitDecimal(&stri);
            if (stri[0] == ':' && isdigit((unsigned char) stri[1])) {
              stri++;
              minuteNum = getOneOrTwoDigitDecimal(&stri);
              if (stri[0] == ':' && isdigit((unsigned char) stri[1])) {
                stri++;
                secondNum = getOneOrTwoDigitDecimal(&stri);
                if (stri[0] == '.' && isdigit((unsigned char) stri[1])) {
                  stri++;
                  numStri = stri;
                  stri += strspn(stri, "0123456789");
                  numDigits = (memSizeType) (stri - numStri);
                  if (numDigits > 6) {
                    roundUp = numStri[6] >= '5';
                    memcpy(decimalBuffer, numStri, 6);
                  } else if (numDigits == 6) {
                    memcpy(decimalBuffer, numStri, 6);
                  } else {
                    memcpy(decimalBuffer, numStri, numDigits);
                    memset(&decimalBuffer[numDigits], '0', 6 - numDigits);
                  } /* if */
                  decimalBuffer[6] = '\0';
                  okay = sscanf(decimalBuffer, FMT_D, &microSecondNum) == 1;
                } /* if */
              } /* if */
            } /* if */
          } /* if */
        } /* if */
      } /* if */
    } else if (stri[0] == ':' && isdigit((unsigned char) stri[1]) &&
               numDigits <= 2 && !negative) {
      *isTime = TRUE;
      okay = TRUE;
      hourNum = getOneOrTwoDigitDecimal(&numStri);
      stri++;
      minuteNum = getOneOrTwoDigitDecimal(&stri);
      if (stri[0] == ':' && isdigit((unsigned char) stri[1])) {
        stri++;
        secondNum = getOneOrTwoDigitDecimal(&stri);
        if (stri[0] == '.' && isdigit((unsigned char) stri[1])) {
          stri++;
          numStri = stri;
          stri += strspn((const char *) stri, "0123456789");
          numDigits = (memSizeType) (stri - numStri);
          if (numDigits > 6) {
            roundUp = numStri[6] >= '5';
            memcpy(decimalBuffer, numStri, 6);
          } else if (numDigits == 6) {
            memcpy(decimalBuffer, numStri, 6);
          } else {
            memcpy(decimalBuffer, numStri, numDigits);
            memset(&decimalBuffer[numDigits], '0', 6 - numDigits);
          } /* if */
          decimalBuffer[6] = '\0';
          okay = sscanf(decimalBuffer, FMT_D, &microSecondNum) == 1;
        } /* if */
      } /* if */
    } else {
      okay = FALSE;
    } /* if */
    okay &= stri[0] == '\0';
    okay &= dateIsOkay(yearNum, monthNum, dayNum) &&
            hourNum   >= 0 && hourNum   <= 23 &&
            minuteNum >= 0 && minuteNum <= 59 &&
            secondNum >= 0 && secondNum <= 59 &&
            microSecondNum >= 0 && microSecondNum <= 999999;
    if (okay && roundUp) {
      microSecondNum++;
      if (microSecondNum == 1000000) {
        microSecondNum = 0;
        secondNum++;
        if (secondNum == 60) {
          secondNum = 0;
          minuteNum++;
          if (minuteNum == 60) {
            minuteNum = 0;
            hourNum++;
            if (hourNum == 24) {
              hourNum = 0;
              dayNum++;
              if (dayNum > monthDays[isLeapYear(yearNum)][monthNum - 1]) {
                dayNum = 1;
                monthNum++;
                if (monthNum > 12) {
                  monthNum = 1;
                  /* The number of digits assigned to yearNum */
                  /* is limited to DECIMAL_DIGITS_IN_INTTYPE  */
                  /* digits. The maximum assigned to yearNum  */
                  /* is 10^DECIMAL_DIGITS_IN_INTTYPE - 1.     */
                  /* Since yearNum is encoded with base 2     */
                  /* (and not with decimal encoding)          */
                  /* incrementing yearNum cannot overflow.    */
                  yearNum++;
                } /* if */
              } /* if */
            } /* if */
          } /* if */
        } /* if */
      } /* if */
    } /* if */
    if (okay) {
      *year        = yearNum;
      *month       = monthNum;
      *day         = dayNum;
      *hour        = hourNum;
      *minute      = minuteNum;
      *second      = secondNum;
      *microSecond = microSecondNum;
    } /* if */
    logFunction(if (okay) {
                  printf("assignTime(\"%s\", "
                         F_D(04) "-" F_D(02) "-" F_D(02) " "
                         F_D(02) ":" F_D(02) ":" F_D(02) "."
                         F_D(06) ", %d) --> %d\n",
                         isoDate, *year, *month, *day,
                         *hour, *minute, *second,
                         *microSecond, *isTime, okay);
                } else {
                  printf("assignTime(\"%s\", *) --> %d\n",
                         isoDate, okay);
                });
    return okay;
  } /* assignTime */



/**
 *  Assign a year to microsecond duration from the given 'isoDuration'.
 *  The accepted format is inspired by the ISO 8601 Duration Format:
 *  P [[-]nY] [[-]nM] [[-]nD] [ T [[-]nH] [[-]nM] [[-]n[.f]S] ]
 *  @param isoDuration String with an ISO-inspired duration format.
 */
boolType assignIsoDuration (const const_ustriType isoDuration,
    intType *year, intType *month, intType *day, intType *hour,
    intType *minute, intType *second, intType *microSecond)
  {
    const_ustriType stri;
    const_ustriType numStri;
    const_ustriType digitStri;
    unsigned int unit = 0;
    boolType datePart = TRUE;
    boolType aUnitIsPresent = FALSE;
    boolType negativeSeconds = FALSE;
    boolType roundUp = FALSE;
    memSizeType microsecStriLen;
    char microsecStri[6 + NULL_TERMINATION_LEN];
    intType yearDuration = 0;
    intType monthDuration = 0;
    intType dayDuration = 0;
    intType hourDuration = 0;
    intType minuteDuration = 0;
    intType secondDuration = 0;
    intType microSecondDuration = 0;
    boolType okay = TRUE;

  /* assignIsoDuration */
    logFunction(printf("assignIsoDuration(\"%s\", *)\n",
                       isoDuration););
    stri = isoDuration;
    if (*stri != 'P') {
      okay = FALSE;
    } else {
      stri++;
      while (*stri != '\0' && okay) {
        numStri = stri;
        if (*stri == '-') {
          stri++;
        } /* if */
        digitStri = stri;
        stri += strspn((const char *) stri, "0123456789");
        if (unlikely(stri - digitStri > DECIMAL_DIGITS_IN_INTTYPE)) {
          okay = FALSE;
        } else if (*stri != '\0') {
          /* printf("switch %c\n", *stri); */
          switch (*stri) {
            case 'Y':
              if (datePart && unit < 1) {
                okay &= sscanf((const char *) numStri, FMT_D "Y", &yearDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 1;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case 'M':
              if (datePart && unit < 2) {
                okay &= sscanf((const char *) numStri, FMT_D "M", &monthDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 2;
              } else if (!datePart && unit < 6) {
                okay &= sscanf((const char *) numStri, FMT_D "M", &minuteDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 6;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case 'D':
              if (datePart && unit < 3) {
                okay &= sscanf((const char *) numStri, FMT_D "D", &dayDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 3;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case 'T':
              if (datePart && unit < 4 && numStri == stri) {
                aUnitIsPresent = FALSE;
                datePart = FALSE;
                stri++;
                unit = 4;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case 'H':
              if (!datePart && unit < 5) {
                okay &= sscanf((const char *) numStri, FMT_D "H", &hourDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 5;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case 'S':
              if (!datePart && unit < 7) {
                okay &= sscanf((const char *) numStri, FMT_D "S", &secondDuration) == 1;
                aUnitIsPresent = okay;
                stri++;
                unit = 7;
              } else {
                okay = FALSE;
              } /* if */
              break;
            case '.':
              if (!datePart && unit < 8) {
                negativeSeconds = *numStri == '-';
                okay &= sscanf((const char *) numStri, FMT_D ".", &secondDuration) == 1;
                if (okay) {
                  stri++;
                  numStri = stri;
                  stri += strspn((const char *) stri, "0123456789");
                  if (numStri == stri) {
                    okay = FALSE;
                  } else {
                    microsecStriLen = (memSizeType) (stri - numStri);
                    if (microsecStriLen > 6) {
                      roundUp = numStri[6] >= '5';
                      memcpy(microsecStri, numStri, 6);
                    } else if (microsecStriLen == 6) {
                      memcpy(microsecStri, numStri, 6);
                    } else {
                      memcpy(microsecStri, numStri, microsecStriLen);
                      memset(&microsecStri[microsecStriLen], '0', 6 - microsecStriLen);
                    } /* if */
                    microsecStri[6] = '\0';
                    okay &= sscanf((const char *) microsecStri, FMT_D, &microSecondDuration) == 1;
                    if (okay) {
                      if (roundUp) {
                        microSecondDuration++;
                        if (microSecondDuration == 1000000) {
                          microSecondDuration = 0;
                          if (negativeSeconds) {
                            secondDuration--;
                          } else {
                            secondDuration++;
                          } /* if */
                        } /* if */
                      } /* if */
                      if (negativeSeconds) {
                        microSecondDuration = -microSecondDuration;
                      } /* if */
                      if (*stri == 'S' && stri[1] == '\0') {
                        aUnitIsPresent = okay;
                        stri++;
                      } else {
                        okay = FALSE;
                      } /* if */
                    } /* if */
                  } /* if */
                } /* if */
                unit = 8;
              } else {
                okay = FALSE;
              } /* if */
              break;
            default:
              okay = FALSE;
              break;
          } /* switch */
        } else {
          okay = FALSE;
        } /* if */
      } /* while */
    } /* if */
    if (!aUnitIsPresent) {
      okay = FALSE;
    } /* if */
    if (okay) {
      *year        = yearDuration;
      *month       = monthDuration;
      *day         = dayDuration;
      *hour        = hourDuration;
      *minute      = minuteDuration;
      *second      = secondDuration;
      *microSecond = microSecondDuration;
    } /* if */
    logFunction(if (okay) {
                  printf("assignIsoDuration(\"%s\", "
                         F_D(04) "-" F_D(02) "-" F_D(02) " "
                         F_D(02) ":" F_D(02) ":" F_D(02) "."
                         F_D(06) ") --> %d\n",
                         isoDuration, *year, *month, *day,
                         *hour, *minute, *second,
                         *microSecond, okay);
                } else {
                  printf("assignIsoDuration(\"%s\", *) --> %d\n",
                         isoDuration, okay);
                });
    return okay;
  } /* assignIsoDuration */
