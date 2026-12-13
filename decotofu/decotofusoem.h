#ifndef DECOTOFUSOEM_H
#define DECOTOFUSOEM_H

#include <stddef.h>
#include "soem/soem.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__has_include)
#  if __has_include("decotofusoem_version.h")
#    include "decotofusoem_version.h"
#  endif
#endif

#ifndef DECOTOFUSOEM_VERSION_STRING
#define DECOTOFUSOEM_VERSION_STRING "2.0.0"
#endif

/* Parcel: the small set of pointers the JVM and the cyclic thread share.
   The member order is part of the ABI, it is mirrored by SoemEtherCAT.
   ecx_parcelt in DecoTofu: not one member may be added, removed or moved. */
typedef struct ecx_parcel
{
  ecx_contextt        *context;
  OSAL_THREAD_HANDLE  *thread;
  int                 *wkc;
  int64               *cycletime;
  boolean             *dorun;
  boolean             *isprocess;
} ecx_parcelt;

/* Context lifecycle.
   ec_redport(context) returns the redundant-port storage owned by context and
   freed by ec_free_context(). Callers of ecx_init_redundant() must pass
   ec_redport(context) and must not overwrite context->port.redport with an
   externally allocated buffer. */
ecx_contextt * ec_malloc_context(void);
void ec_free_context(ecx_contextt * context);
ecx_redportt * ec_redport(ecx_contextt * context);

/* Parcel and cyclic thread lifecycle.
   Lifecycle operations on the same ecx_parcelt (ec_run, ec_wait_thread,
   ec_stop, ec_free_parcel) must be serialized externally by the caller.
   Context reconfiguration and teardown calls (ecx_config_init,
   ecx_config_map_group, ecx_configdc, ecx_close, ec_free_context) must not
   run concurrently with the cyclic thread; stop and wait for the thread
   (ec_stop() or ec_wait_thread() returning 1) first.
   ec_wait_thread() returns 1 when the cyclic thread has exited (or no thread
   was running), 0 when the wait timed out and the thread is still running,
   and -1 on invalid arguments, OS wait failure, or when timed wait is not
   supported on the target platform.
   ec_stop() stores *parcel->dorun = FALSE (release semantics, when
   parcel->dorun != NULL) and calls ec_wait_thread(parcel, timeoutMillis).
   Even when it returns 0 or -1, *parcel->dorun remains FALSE; returning 0
   means the thread is still running and the caller must wait again before
   closing or freeing context.
   ec_free_parcel() expects the caller to stop and wait for the cyclic thread
   first. As a safety guard on Windows and POSIX targets (_WIN32, __linux__,
   __APPLE__), if a thread handle is still active, ec_free_parcel() signals
   *parcel->dorun = FALSE and waits for exit; if exit cannot be confirmed, it
   returns without freeing the parcel or its sub-blocks to avoid a
   use-after-free. */
ecx_parcelt * ec_malloc_parcel(ecx_contextt * context);
void ec_free_parcel(ecx_parcelt * parcel);
int ec_run(ecx_parcelt * parcel);
int ec_wait_thread(ecx_parcelt * parcel, int timeoutMillis);
int ec_stop(ecx_parcelt * parcel, int timeoutMillis);

/* Adapter enumeration */
ec_adaptert * ec_adapters(void);
void ec_free_adapters_list(ec_adaptert * list);

/* ABI / version introspection */
const char * ec_version(void);
size_t ec_sizeof_context(void);
size_t ec_sizeof_parcel(void);
size_t ec_sizeof_slave(void);
size_t ec_sizeof_group(void);
int ec_max_slave(void);
int ec_max_group(void);

#ifdef __cplusplus
}
#endif

#endif /* DECOTOFUSOEM_H */
