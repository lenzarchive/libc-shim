#pragma once
#include_next <unistd.h>
#include <windows.h>
#ifndef _SC_2_CHAR_TERM
#define _SC_2_CHAR_TERM 1
#endif
#ifndef _SC_2_C_BIND
#define _SC_2_C_BIND 2
#endif
#ifndef _SC_2_C_DEV
#define _SC_2_C_DEV 3
#endif
#ifndef _SC_2_FORT_DEV
#define _SC_2_FORT_DEV 4
#endif
#ifndef _SC_2_FORT_RUN
#define _SC_2_FORT_RUN 5
#endif
#ifndef _SC_2_LOCALEDEF
#define _SC_2_LOCALEDEF 6
#endif
#ifndef _SC_2_SW_DEV
#define _SC_2_SW_DEV 7
#endif
#ifndef _SC_2_UPE
#define _SC_2_UPE 8
#endif
#ifndef _SC_2_VERSION
#define _SC_2_VERSION 9
#endif
#ifndef _SC_AIO_LISTIO_MAX
#define _SC_AIO_LISTIO_MAX 10
#endif
#ifndef _SC_AIO_MAX
#define _SC_AIO_MAX 11
#endif
#ifndef _SC_AIO_PRIO_DELTA_MAX
#define _SC_AIO_PRIO_DELTA_MAX 12
#endif
#ifndef _SC_ARG_MAX
#define _SC_ARG_MAX 13
#endif
#ifndef _SC_ASYNCHRONOUS_IO
#define _SC_ASYNCHRONOUS_IO 14
#endif
#ifndef _SC_ATEXIT_MAX
#define _SC_ATEXIT_MAX 15
#endif
#ifndef _SC_AVPHYS_PAGES
#define _SC_AVPHYS_PAGES 16
#endif
#ifndef _SC_BC_BASE_MAX
#define _SC_BC_BASE_MAX 17
#endif
#ifndef _SC_BC_DIM_MAX
#define _SC_BC_DIM_MAX 18
#endif
#ifndef _SC_BC_SCALE_MAX
#define _SC_BC_SCALE_MAX 19
#endif
#ifndef _SC_BC_STRING_MAX
#define _SC_BC_STRING_MAX 20
#endif
#ifndef _SC_CHILD_MAX
#define _SC_CHILD_MAX 21
#endif
#ifndef _SC_CLK_TCK
#define _SC_CLK_TCK 22
#endif
#ifndef _SC_COLL_WEIGHTS_MAX
#define _SC_COLL_WEIGHTS_MAX 23
#endif
#ifndef _SC_DELAYTIMER_MAX
#define _SC_DELAYTIMER_MAX 24
#endif
#ifndef _SC_EXPR_NEST_MAX
#define _SC_EXPR_NEST_MAX 25
#endif
#ifndef _SC_FSYNC
#define _SC_FSYNC 26
#endif
#ifndef _SC_GETGR_R_SIZE_MAX
#define _SC_GETGR_R_SIZE_MAX 27
#endif
#ifndef _SC_GETPW_R_SIZE_MAX
#define _SC_GETPW_R_SIZE_MAX 28
#endif
#ifndef _SC_IOV_MAX
#define _SC_IOV_MAX 29
#endif
#ifndef _SC_JOB_CONTROL
#define _SC_JOB_CONTROL 30
#endif
#ifndef _SC_LINE_MAX
#define _SC_LINE_MAX 31
#endif
#ifndef _SC_LOGIN_NAME_MAX
#define _SC_LOGIN_NAME_MAX 32
#endif
#ifndef _SC_MAPPED_FILES
#define _SC_MAPPED_FILES 33
#endif
#ifndef _SC_MEMLOCK
#define _SC_MEMLOCK 34
#endif
#ifndef _SC_MEMLOCK_RANGE
#define _SC_MEMLOCK_RANGE 35
#endif
#ifndef _SC_MEMORY_PROTECTION
#define _SC_MEMORY_PROTECTION 36
#endif
#ifndef _SC_MESSAGE_PASSING
#define _SC_MESSAGE_PASSING 37
#endif
#ifndef _SC_MONOTONIC_CLOCK
#define _SC_MONOTONIC_CLOCK 38
#endif
#ifndef _SC_MQ_OPEN_MAX
#define _SC_MQ_OPEN_MAX 39
#endif
#ifndef _SC_MQ_PRIO_MAX
#define _SC_MQ_PRIO_MAX 40
#endif
#ifndef _SC_NGROUPS_MAX
#define _SC_NGROUPS_MAX 41
#endif
#ifndef _SC_NPROCESSORS_CONF
#define _SC_NPROCESSORS_CONF 42
#endif
#ifndef _SC_NPROCESSORS_ONLN
#define _SC_NPROCESSORS_ONLN 43
#endif
#ifndef _SC_OPEN_MAX
#define _SC_OPEN_MAX 44
#endif
#ifndef _SC_PAGESIZE
#define _SC_PAGESIZE 45
#endif
#ifndef _SC_PAGE_SIZE
#define _SC_PAGE_SIZE 46
#endif
#ifndef _SC_PASS_MAX
#define _SC_PASS_MAX 47
#endif
#ifndef _SC_PHYS_PAGES
#define _SC_PHYS_PAGES 48
#endif
#ifndef _SC_PRIORITIZED_IO
#define _SC_PRIORITIZED_IO 49
#endif
#ifndef _SC_PRIORITY_SCHEDULING
#define _SC_PRIORITY_SCHEDULING 50
#endif
#ifndef _SC_REALTIME_SIGNALS
#define _SC_REALTIME_SIGNALS 51
#endif
#ifndef _SC_RE_DUP_MAX
#define _SC_RE_DUP_MAX 52
#endif
#ifndef _SC_RTSIG_MAX
#define _SC_RTSIG_MAX 53
#endif
#ifndef _SC_SAVED_IDS
#define _SC_SAVED_IDS 54
#endif
#ifndef _SC_SEMAPHORES
#define _SC_SEMAPHORES 55
#endif
#ifndef _SC_SEM_NSEMS_MAX
#define _SC_SEM_NSEMS_MAX 56
#endif
#ifndef _SC_SEM_VALUE_MAX
#define _SC_SEM_VALUE_MAX 57
#endif
#ifndef _SC_SHARED_MEMORY_OBJECTS
#define _SC_SHARED_MEMORY_OBJECTS 58
#endif
#ifndef _SC_SIGQUEUE_MAX
#define _SC_SIGQUEUE_MAX 59
#endif
#ifndef _SC_STREAM_MAX
#define _SC_STREAM_MAX 60
#endif
#ifndef _SC_SYNCHRONIZED_IO
#define _SC_SYNCHRONIZED_IO 61
#endif
#ifndef _SC_THREADS
#define _SC_THREADS 62
#endif
#ifndef _SC_THREAD_ATTR_STACKADDR
#define _SC_THREAD_ATTR_STACKADDR 63
#endif
#ifndef _SC_THREAD_ATTR_STACKSIZE
#define _SC_THREAD_ATTR_STACKSIZE 64
#endif
#ifndef _SC_THREAD_DESTRUCTOR_ITERATIONS
#define _SC_THREAD_DESTRUCTOR_ITERATIONS 65
#endif
#ifndef _SC_THREAD_KEYS_MAX
#define _SC_THREAD_KEYS_MAX 66
#endif
#ifndef _SC_THREAD_PRIORITY_SCHEDULING
#define _SC_THREAD_PRIORITY_SCHEDULING 67
#endif
#ifndef _SC_THREAD_PRIO_INHERIT
#define _SC_THREAD_PRIO_INHERIT 68
#endif
#ifndef _SC_THREAD_PRIO_PROTECT
#define _SC_THREAD_PRIO_PROTECT 69
#endif
#ifndef _SC_THREAD_SAFE_FUNCTIONS
#define _SC_THREAD_SAFE_FUNCTIONS 70
#endif
#ifndef _SC_THREAD_STACK_MIN
#define _SC_THREAD_STACK_MIN 71
#endif
#ifndef _SC_THREAD_THREADS_MAX
#define _SC_THREAD_THREADS_MAX 72
#endif
#ifndef _SC_TIMERS
#define _SC_TIMERS 73
#endif
#ifndef _SC_TIMER_MAX
#define _SC_TIMER_MAX 74
#endif
#ifndef _SC_TTY_NAME_MAX
#define _SC_TTY_NAME_MAX 75
#endif
#ifndef _SC_TZNAME_MAX
#define _SC_TZNAME_MAX 76
#endif
#ifndef _SC_VERSION
#define _SC_VERSION 77
#endif
#ifndef _SC_XOPEN_CRYPT
#define _SC_XOPEN_CRYPT 78
#endif
#ifndef _SC_XOPEN_ENH_I18N
#define _SC_XOPEN_ENH_I18N 79
#endif
#ifndef _SC_XOPEN_LEGACY
#define _SC_XOPEN_LEGACY 80
#endif
#ifndef _SC_XOPEN_REALTIME
#define _SC_XOPEN_REALTIME 81
#endif
#ifndef _SC_XOPEN_REALTIME_THREADS
#define _SC_XOPEN_REALTIME_THREADS 82
#endif
#ifndef _SC_XOPEN_SHM
#define _SC_XOPEN_SHM 83
#endif
#ifndef _SC_XOPEN_UNIX
#define _SC_XOPEN_UNIX 84
#endif
#ifndef _SC_XOPEN_VERSION
#define _SC_XOPEN_VERSION 85
#endif
static inline long sysconf(int n) {
    SYSTEM_INFO s;
    GetSystemInfo(&s);
    if (n == _SC_PAGESIZE) return (long)s.dwPageSize;
    if (n == _SC_NPROCESSORS_ONLN || n == _SC_NPROCESSORS_CONF) return (long)s.dwNumberOfProcessors;
    return -1;
}
