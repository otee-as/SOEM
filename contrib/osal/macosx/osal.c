/*
 * This software is dual-licensed under GPLv3 and a commercial
 * license. See the file LICENSE.md distributed with this software for
 * full license information.
 */

#include <time.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <osal.h>

#define USECS_PER_SEC 1000000

int osal_usleep(uint32 usec)
{
   struct timespec ts;
   ts.tv_sec = usec / USECS_PER_SEC;
   ts.tv_nsec = (usec % USECS_PER_SEC) * 1000;
   /* usleep is deprecated, use nanosleep instead */
   return nanosleep(&ts, NULL);
}

void osal_get_monotonic_time(ec_timet *ts)
{
   /* Use clock_gettime to prevent possible live-lock.
    * Gettimeofday uses CLOCK_REALTIME that can get NTP timeadjust.
    * If this function preempts timeadjust and it uses vpage it live-locks.
    * Also when using XENOMAI, only clock_gettime is RT safe */
   clock_gettime(CLOCK_MONOTONIC, ts);
}

ec_timet osal_current_time(void)
{
   struct timespec ts;
   clock_gettime(CLOCK_REALTIME, &ts);
   return ts;
}

void osal_time_diff(ec_timet *start, ec_timet *end, ec_timet *diff)
{
   if (end->tv_nsec < start->tv_nsec)
   {
      diff->tv_sec = end->tv_sec - start->tv_sec - 1;
      diff->tv_nsec = end->tv_nsec + 1000000000 - start->tv_nsec;
   }
   else
   {
      diff->tv_sec = end->tv_sec - start->tv_sec;
      diff->tv_nsec = end->tv_nsec - start->tv_nsec;
   }
}

void osal_timer_start(osal_timert *self, uint32 timeout_usec)
{
   struct timespec start_time;
   osal_get_monotonic_time(&start_time);
   
   uint64_t timeout_nsec = (uint64_t)timeout_usec * 1000;
   self->stop_time.tv_sec = start_time.tv_sec + (timeout_nsec / 1000000000);
   self->stop_time.tv_nsec = start_time.tv_nsec + (timeout_nsec % 1000000000);
   
   if (self->stop_time.tv_nsec >= 1000000000)
   {
      self->stop_time.tv_sec++;
      self->stop_time.tv_nsec -= 1000000000;
   }
}

boolean osal_timer_is_expired(osal_timert *self)
{
   struct timespec current_time;
   osal_get_monotonic_time(&current_time);
   
   if (current_time.tv_sec < self->stop_time.tv_sec)
      return FALSE;
   if (current_time.tv_sec > self->stop_time.tv_sec)
      return TRUE;
   return current_time.tv_nsec >= self->stop_time.tv_nsec;
}

void *osal_malloc(size_t size)
{
   return malloc(size);
}

void osal_free(void *ptr)
{
   free(ptr);
}

int osal_thread_create(void *thandle, int stacksize, void *func, void *param)
{
   int ret;
   pthread_attr_t attr;
   pthread_t *threadp;

   threadp = thandle;
   pthread_attr_init(&attr);
   pthread_attr_setstacksize(&attr, stacksize);
   ret = pthread_create(threadp, &attr, func, param);
   if (ret < 0)
   {
      return 0;
   }
   return 1;
}

int osal_thread_create_rt(void *thandle, int stacksize, void *func, void *param)
{
   int ret;
   pthread_attr_t attr;
   struct sched_param schparam;
   pthread_t *threadp;

   threadp = thandle;
   pthread_attr_init(&attr);
   pthread_attr_setstacksize(&attr, stacksize);
   ret = pthread_create(threadp, &attr, func, param);
   pthread_attr_destroy(&attr);
   if (ret < 0)
   {
      return 0;
   }
   memset(&schparam, 0, sizeof(schparam));
   schparam.sched_priority = 40;
   ret = pthread_setschedparam(*threadp, SCHED_FIFO, &schparam);
   if (ret < 0)
   {
      return 0;
   }

   return 1;
}
