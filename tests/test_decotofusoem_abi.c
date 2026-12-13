#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) || defined(__APPLE__)
#include <dlfcn.h>
#include <time.h>
#endif

#include "decotofusoem.h"

#ifndef DECOTOFUSOEM_EXPORT_COUNT
#define DECOTOFUSOEM_EXPORT_COUNT 117
#endif

static int failures = 0;

#define CHECK(cond)                                                       \
  do                                                                      \
  {                                                                       \
    if(!(cond))                                                           \
    {                                                                     \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
      failures++;                                                         \
    }                                                                     \
  } while(0)

static int is_symbol_line(const char * s)
{
  size_t  i;

  if(s[0] == '\0')
  {
    return 0;
  }
  if(!(isalpha((unsigned char)s[0]) || s[0] == '_'))
  {
    return 0;
  }
  for(i = 1; s[i] != '\0'; i++)
  {
    if(!(isalnum((unsigned char)s[i]) || s[i] == '_'))
    {
      return 0;
    }
  }
  return 1;
}

static void test_all_exports_resolve(void)
{
  FILE *  fp;
  char    line[256];
  int     count = 0;
#if defined(_WIN32)
  HMODULE handle;
#else
  void *  handle;
#endif

  fp = fopen(DECOTOFUSOEM_EXPORTS_PATH, "r");
  CHECK(fp != NULL);
  if(fp == NULL)
  {
    return;
  }

#if defined(_WIN32)
  handle = LoadLibraryA(DECOTOFUSOEM_LIBRARY_PATH);
  CHECK(handle != NULL);
#else
  handle = dlopen(DECOTOFUSOEM_LIBRARY_PATH, RTLD_NOW | RTLD_LOCAL);
  CHECK(handle != NULL);
#endif

  if(handle != NULL)
  {
    while(fgets(line, sizeof(line), fp) != NULL)
    {
      size_t  len = strlen(line);

      while(len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      {
        line[--len] = '\0';
      }
      if(!is_symbol_line(line))
      {
        continue;
      }
      count++;
#if defined(_WIN32)
      if(GetProcAddress(handle, line) == NULL)
      {
        fprintf(stderr, "FAIL: missing exported symbol '%s'\n", line);
        failures++;
      }
#else
      if(dlsym(handle, line) == NULL)
      {
        fprintf(stderr, "FAIL: missing exported symbol '%s'\n", line);
        failures++;
      }
#endif
    }
#if defined(_WIN32)
    CHECK(GetProcAddress(handle, "ecatthread") == NULL);
    CHECK(GetProcAddress(handle, "ec_sync") == NULL);
    CHECK(GetProcAddress(handle, "ecx_setupnic") == NULL);
    (void)FreeLibrary(handle);
#elif defined(__linux__)
    CHECK(dlsym(handle, "ecatthread") == NULL);
    CHECK(dlsym(handle, "ec_sync") == NULL);
    CHECK(dlsym(handle, "ecx_setupnic") == NULL);
    (void)dlclose(handle);
#else
    /* macOS Mach-O ld rejects --version-script so defined symbols are exported
       globally there; non-export checks are intentionally skipped on macOS. */
    (void)dlclose(handle);
#endif
  }

  (void)fclose(fp);
  /* Verify parser parity with CMake's configure-time count and pin the ABI count. */
  CHECK(count == DECOTOFUSOEM_EXPORT_COUNT);
  CHECK(DECOTOFUSOEM_EXPORT_COUNT == 117);
}

static void test_introspection(void)
{
  const char * ver = ec_version();

  CHECK(ver != NULL);
  CHECK(strcmp(ver, DECOTOFUSOEM_VERSION_STRING) == 0);
  CHECK(ec_sizeof_context() == sizeof(ecx_contextt));
  CHECK(ec_sizeof_parcel() == sizeof(ecx_parcelt));
  CHECK(ec_sizeof_slave() == sizeof(ec_slavet));
  CHECK(ec_sizeof_group() == sizeof(ec_groupt));
  CHECK(ec_max_slave() == EC_MAXSLAVE);
  CHECK(ec_max_group() == EC_MAXGROUP);

  /* Verify ecx_parcelt ABI layout order and packed pointer size. */
  CHECK(offsetof(ecx_parcelt, context) == 0);
  CHECK(offsetof(ecx_parcelt, context) < offsetof(ecx_parcelt, thread));
  CHECK(offsetof(ecx_parcelt, thread) < offsetof(ecx_parcelt, wkc));
  CHECK(offsetof(ecx_parcelt, wkc) < offsetof(ecx_parcelt, cycletime));
  CHECK(offsetof(ecx_parcelt, cycletime) < offsetof(ecx_parcelt, dorun));
  CHECK(offsetof(ecx_parcelt, dorun) < offsetof(ecx_parcelt, isprocess));
  CHECK(sizeof(ecx_parcelt) == 6 * sizeof(void *));
}

static void test_lifecycle_and_thread(void)
{
  ecx_contextt * ctx;
  ecx_parcelt *  parcel;
  ecx_parcelt *  parcel2;
  ecx_parcelt    bad;

  CHECK(ec_run(NULL) == 0);
  CHECK(ec_wait_thread(NULL, 0) == -1);
  CHECK(ec_stop(NULL, 0) == -1);
  CHECK(ec_redport(NULL) == NULL);
  ec_free_parcel(NULL);
  ec_free_context(NULL);
  ec_free_adapters_list(NULL);

  ctx = ec_malloc_context();
  CHECK(ctx != NULL);
  if(ctx == NULL)
  {
    return;
  }
  CHECK(ec_redport(ctx) != NULL);

  parcel = ec_malloc_parcel(ctx);
  CHECK(parcel != NULL);
  if(parcel != NULL)
  {
    CHECK(parcel->context == ctx);
    CHECK(*parcel->dorun == FALSE);
    CHECK(*parcel->isprocess == FALSE);
    CHECK(*parcel->wkc == 0);
    CHECK(*parcel->cycletime == 0);

    bad = *parcel;
    bad.context = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    bad.thread = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    bad.wkc = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    bad.cycletime = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    bad.dorun = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    bad.isprocess = NULL;
    CHECK(ec_run(&bad) == 0);

    bad = *parcel;
    *bad.dorun = TRUE;
    bad.thread = NULL;
    CHECK(ec_wait_thread(&bad, 0) == -1);
    CHECK(ec_stop(&bad, 0) == -1);
    CHECK(*bad.dorun == FALSE);

    /* Calling ec_wait_thread / ec_stop before ec_run reports no active thread
       and resets *parcel->dorun to FALSE. */
    CHECK(ec_wait_thread(parcel, 0) == 1);
    *parcel->dorun = TRUE;
    CHECK(ec_stop(parcel, 0) == 1);
    CHECK(*parcel->dorun == FALSE);

    /* Run 1: *dorun is FALSE, so ecatthread exits immediately without sending
       frames on any NIC; duplicate ec_run before wait must be rejected. */
    *parcel->cycletime = 1000000;
    *parcel->dorun = FALSE;
    CHECK(ec_run(parcel) != 0);
    CHECK(ec_run(parcel) == 0);
    CHECK(ec_wait_thread(parcel, -1) == 1);
    CHECK(ec_wait_thread(parcel, 0) == 1);
    CHECK(*parcel->isprocess == FALSE);

    /* Run 2: ec_run followed by ec_stop(-1) joins cleanly across all POSIX/Win32 targets. */
    CHECK(ec_run(parcel) != 0);
    CHECK(ec_stop(parcel, -1) == 1);
    CHECK(*parcel->dorun == FALSE);

#if defined(_WIN32) || defined(DECOTOFUSOEM_HAVE_PTHREAD_CLOCKJOIN_NP) || defined(DECOTOFUSOEM_HAVE_PTHREAD_TIMEDJOIN_NP)
    /* Run 3: timed wait/stop when supported by the target platform. */
    CHECK(ec_run(parcel) != 0);
    CHECK(ec_wait_thread(parcel, 2000) == 1);
    CHECK(ec_run(parcel) != 0);
    CHECK(ec_stop(parcel, 2000) == 1);
    CHECK(*parcel->dorun == FALSE);
#endif

    ec_free_parcel(parcel);
  }

  /* ec_free_parcel must also release the native thread handle/pthread cleanly
     when a finished thread was not joined via ec_wait_thread. */
  parcel2 = ec_malloc_parcel(ctx);
  CHECK(parcel2 != NULL);
  if(parcel2 != NULL)
  {
    *parcel2->cycletime = 1000000;
    *parcel2->dorun = FALSE;
    *parcel2->isprocess = TRUE;
    CHECK(ec_run(parcel2) != 0);
#if defined(_WIN32)
    CHECK(*(HANDLE *)parcel2->thread != NULL);
    CHECK(WaitForSingleObject(*(HANDLE *)parcel2->thread, 2000) == WAIT_OBJECT_0);
#else
    {
      int              tries;
      struct timespec  step = { 0, 1000000L };

      for(tries = 0; tries < 2000; tries++)
      {
#if defined(__GNUC__) || defined(__clang__)
        if(__atomic_load_n(parcel2->isprocess, __ATOMIC_ACQUIRE) == FALSE)
        {
          break;
        }
#else
        if(*(const volatile boolean *)parcel2->isprocess == FALSE)
        {
          break;
        }
#endif
        (void)nanosleep(&step, NULL);
      }
      CHECK(*parcel2->isprocess == FALSE);
      (void)nanosleep(&step, NULL);
    }
#endif
    ec_free_parcel(parcel2);
  }

  ec_free_context(ctx);
}

static void test_adapters_enumeration(void)
{
  ec_adaptert * list = ec_adapters();
  ec_adaptert * cur  = list;
  int           hops = 0;

  while(cur != NULL && hops < 1024)
  {
    CHECK(memchr(cur->name, '\0', EC_MAXLEN_ADAPTERNAME) != NULL);
    CHECK(memchr(cur->desc, '\0', EC_MAXLEN_ADAPTERNAME) != NULL);
    cur = cur->next;
    hops++;
  }
  CHECK(hops < 1024);
  ec_free_adapters_list(list);
}

int main(void)
{
  test_all_exports_resolve();
  test_introspection();
  test_lifecycle_and_thread();
  test_adapters_enumeration();

  if(failures != 0)
  {
    fprintf(stderr, "decotofusoem_abi: %d failure(s)\n", failures);
    return 1;
  }
  printf("decotofusoem_abi: all tests passed\n");
  return 0;
}
