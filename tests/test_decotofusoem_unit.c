#define EC_FREE_PARCEL_WAIT_MS 100
#include "../decotofu/decotofusoem.c"

#include <stdio.h>
#include <stdlib.h>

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

static void test_ec_sync_cycletime_nonpositive(void)
{
  int64  offsettime = 12345;
  int64  integral   = 77;

  ec_sync(100000, 0, &offsettime, &integral);
  CHECK(offsettime == 0);
  CHECK(integral == 77);

  offsettime = -999;
  ec_sync(100000, -1000000, &offsettime, &integral);
  CHECK(offsettime == 0);
  CHECK(integral == 77);

  offsettime = 456;
  ec_sync(100000, INT64_MIN, &offsettime, &integral);
  CHECK(offsettime == 0);
  CHECK(integral == 77);
}

static void test_ec_sync_normal_pi(void)
{
  int64  offsettime = 0;
  int64  integral   = 0;

  /* reftime = 60000, ref = 50000 => delta = +10000 => integral=1, offset=-100 */
  ec_sync(60000, 1000000, &offsettime, &integral);
  CHECK(integral == 1);
  CHECK(offsettime == -100);

  /* reftime = 40000 => delta = -10000 => integral=0, offset=+100 */
  ec_sync(40000, 1000000, &offsettime, &integral);
  CHECK(integral == 0);
  CHECK(offsettime == 100);

  /* reftime = 990000 => r - 50000 = 940000 (> 500000) => wrapped delta = -60000 */
  ec_sync(990000, 1000000, &offsettime, &integral);
  CHECK(integral == -1);
  CHECK(offsettime == 600);
}

static void test_ec_sync_extreme_reftime_and_windup(void)
{
  int64  extremes[] = {
    INT64_MIN,
    INT64_MIN + 1,
    -(INT64_MAX - 1),
    -1LL,
    0LL,
    INT64_MAX - 1,
    INT64_MAX
  };
  size_t  i;
  int64   cycletimes[] = { 1000LL, 1000000LL, INT64_MAX };
  size_t  j;

  for(j = 0; j < sizeof(cycletimes) / sizeof(cycletimes[0]); j++)
  {
    int64  cycle = cycletimes[j];
    int64  half  = cycle / 2;

    for(i = 0; i < sizeof(extremes) / sizeof(extremes[0]); i++)
    {
      int64  offsettime = 0;
      int64  integral   = 0;

      ec_sync(extremes[i], cycle, &offsettime, &integral);
      CHECK(offsettime >= -half);
      CHECK(offsettime <= half);
    }
  }

  /* Verify positive/negative integrator clamping (cycle=1000 => max_integral=5000). */
  {
    int64  offsettime = 0;
    int64  integral   = 4999;

    ec_sync(50200, 1000, &offsettime, &integral);
    CHECK(integral == 5000);
    ec_sync(50200, 1000, &offsettime, &integral);
    CHECK(integral == 5000);
    CHECK(offsettime >= -500 && offsettime <= 500);

    integral = -4999;
    ec_sync(49800, 1000, &offsettime, &integral);
    CHECK(integral == -5000);
    ec_sync(49800, 1000, &offsettime, &integral);
    CHECK(integral == -5000);
    CHECK(offsettime >= -500 && offsettime <= 500);

    /* If cycletime shrinks dynamically, pre-existing integral windup clamps down. */
    integral = 1000000;
    ec_sync(50000, 1000, &offsettime, &integral);
    CHECK(integral == 5000);
    CHECK(offsettime >= -500 && offsettime <= 500);
  }
}

static void test_ec_cycle_step(void)
{
  CHECK(ec_cycle_step(0, 100) == 0);
  CHECK(ec_cycle_step(-1000, 500) == 0);
  CHECK(ec_cycle_step(INT64_MIN, 500) == 0);
  CHECK(ec_cycle_step(1000000, -1000001) == 0);
  CHECK(ec_cycle_step(1000000, INT64_MIN) == 0);
  CHECK(ec_cycle_step(1000000, -500) == 999500);
  CHECK(ec_cycle_step(1000000, 500) == 1000500);
  CHECK(ec_cycle_step(INT64_MAX, 1000) == EC_MAX_SLEEP_NSEC);
  CHECK(ec_cycle_step(EC_MAX_SLEEP_NSEC, 1) == EC_MAX_SLEEP_NSEC);
}

#if defined(__linux__) || defined(_WIN32)
typedef struct
{
  boolean * dorun;
  int       delay_ms;
} ec_sleep_stop_argt;

#if defined(_WIN32)
static DWORD WINAPI ec_sleep_stop_proc(LPVOID ptr)
{
  ec_sleep_stop_argt * arg = (ec_sleep_stop_argt *)ptr;

  Sleep((DWORD)arg->delay_ms);
  ec_atomic_store_bool(arg->dorun, FALSE);
  return 0;
}
#else
static void * ec_sleep_stop_proc(void * ptr)
{
  ec_sleep_stop_argt * arg = (ec_sleep_stop_argt *)ptr;
  struct timespec      delay;

  delay.tv_sec = arg->delay_ms / 1000;
  delay.tv_nsec = (long)(arg->delay_ms % 1000) * 1000000L;
  (void)nanosleep(&delay, NULL);
  ec_atomic_store_bool(arg->dorun, FALSE);
  return NULL;
}
#endif

static void test_ec_timespec_and_timer(void)
{
  struct timespec  ts;
  ec_timert        timer;
  struct timespec  before;
  struct timespec  after;

  ts.tv_sec = 1;
  ts.tv_nsec = 900000000L;
  ec_timespec_add(&ts, 200000000LL);
  CHECK(ts.tv_sec == 2 && ts.tv_nsec == 100000000L);

  ec_timespec_add(&ts, -200000000LL);
  CHECK(ts.tv_sec == 1 && ts.tv_nsec == 900000000L);

  ts.tv_sec = 10;
  ts.tv_nsec = 500000000L;
  ec_timespec_add(&ts, 2500000000LL);
  CHECK(ts.tv_sec == 13 && ts.tv_nsec == 0L);

  ts.tv_sec = 10;
  ts.tv_nsec = 0L;
  ec_timespec_add(&ts, -2500000000LL);
  CHECK(ts.tv_sec == 7 && ts.tv_nsec == 500000000L);

  ts.tv_sec = 5;
  ts.tv_nsec = 0L;
  ec_timespec_add(&ts, -1LL);
  CHECK(ts.tv_sec == 4 && ts.tv_nsec == 999999999L);

  ts.tv_sec = 100;
  ts.tv_nsec = 0L;
  ec_timespec_add(&ts, EC_MAX_SLEEP_NSEC);
  CHECK(ts.tv_sec == (time_t)(100LL + (EC_MAX_SLEEP_NSEC / EC_NSEC_PER_SEC)));
  CHECK(ts.tv_nsec == (long)(EC_MAX_SLEEP_NSEC % EC_NSEC_PER_SEC));

  ec_timer_start(&timer);
  CHECK(timer.deadline.tv_nsec >= 0L);
  CHECK(timer.deadline.tv_nsec < (long)EC_NSEC_PER_SEC);
  CHECK((timer.deadline.tv_nsec % (long)EC_NSEC_PER_MSEC) == 0L);

  /* Non-positive sleep step must resync cleanly without moving deadline backwards. */
  ec_monotonic_now(&before);
  ec_timer_sleep(&timer, 0, NULL);
  CHECK(ec_timespec_le(&before, &timer.deadline));

  ec_monotonic_now(&before);
  ec_timer_sleep(&timer, -1000000LL, NULL);
  CHECK(ec_timespec_le(&before, &timer.deadline));

  /* Overrun > 1 cycle must resync deadline instead of leaving it 2s in the past. */
  timer.deadline = before;
  timer.deadline.tv_sec -= 2;
  ec_timer_sleep(&timer, 1000000LL, NULL);
  CHECK(ec_timespec_le(&before, &timer.deadline));

  /* Short positive sleep advances deadline and waits until >= deadline. */
  ec_timer_start(&timer);
  ec_timer_sleep(&timer, 1000000LL, NULL);
  ec_monotonic_now(&after);
  CHECK(ec_timespec_le(&timer.deadline, &after));

  /* Long sleep interrupted via dorun = FALSE must return promptly (< 1 s). */
  {
    boolean          dorun_false = FALSE;
    struct timespec  limit;

    ec_timer_start(&timer);
    ec_monotonic_now(&limit);
    ec_timespec_add(&limit, EC_NSEC_PER_SEC);
    ec_timer_sleep(&timer, 5000000000LL, &dorun_false);
    ec_monotonic_now(&after);
    CHECK(ec_timespec_le(&after, &limit));
  }

  /* Active 5 s sleep interrupted mid-way (~30 ms) by another thread must stop
     within the 50 ms slice (< 2 s). */
  {
    boolean             dorun_live = TRUE;
    ec_sleep_stop_argt  arg;
    struct timespec     limit;
#if defined(_WIN32)
    HANDLE              helper;
#else
    pthread_t           helper;
    int                 rc;
#endif

    arg.dorun = &dorun_live;
    arg.delay_ms = 30;
    ec_timer_start(&timer);
    ec_monotonic_now(&limit);
    ec_timespec_add(&limit, 2LL * EC_NSEC_PER_SEC);
#if defined(_WIN32)
    helper = CreateThread(NULL, 0, ec_sleep_stop_proc, &arg, 0, NULL);
    CHECK(helper != NULL);
    if(helper != NULL)
    {
      ec_timer_sleep(&timer, 5000000000LL, &dorun_live);
      ec_monotonic_now(&after);
      CHECK(WaitForSingleObject(helper, 2000) == WAIT_OBJECT_0);
      (void)CloseHandle(helper);
      CHECK(ec_timespec_le(&after, &limit));
      CHECK(!ec_atomic_load_bool(&dorun_live));
    }
#else
    rc = pthread_create(&helper, NULL, ec_sleep_stop_proc, &arg);
    CHECK(rc == 0);
    if(rc == 0)
    {
      ec_timer_sleep(&timer, 5000000000LL, &dorun_live);
      ec_monotonic_now(&after);
      CHECK(pthread_join(helper, NULL) == 0);
      CHECK(ec_timespec_le(&after, &limit));
      CHECK(!ec_atomic_load_bool(&dorun_live));
    }
#endif
  }
}
#endif

static void test_atomic_helpers(void)
{
  boolean  flag = FALSE;
  int      wkc = 0;
  int64    cycle = 0;
  int64    big_cycle = ((int64)0x12345678LL << 32) | 0x9ABCDEF0LL;

  CHECK(ec_atomic_load_bool(&flag) == FALSE);
  ec_atomic_store_bool(&flag, TRUE);
  CHECK(ec_atomic_load_bool(&flag) == TRUE);
  ec_atomic_store_bool(&flag, FALSE);
  CHECK(ec_atomic_load_bool(&flag) == FALSE);

  ec_atomic_store_int(&wkc, 42);
  CHECK(wkc == 42);
  ec_atomic_store_int(&wkc, -1);
  CHECK(wkc == -1);

  cycle = big_cycle;
  CHECK(ec_atomic_load_int64(&cycle) == big_cycle);
  cycle = -big_cycle;
  CHECK(ec_atomic_load_int64(&cycle) == -big_cycle);
}

static void test_context_and_parcel_zero_init(void)
{
  ecx_contextt * ctx = ec_malloc_context();
  ecx_parcelt *  parcel;

  CHECK(ctx != NULL);
  if(ctx != NULL)
  {
    CHECK(ctx->port.redport != NULL);
    CHECK(ec_redport(ctx) == ctx->port.redport);
#if defined(__linux__)
    CHECK(ctx->port.sockhandle == -1);
    CHECK(ctx->port.redport->sockhandle == -1);
#endif
    CHECK(ctx->elist.head == 0);
    CHECK(ctx->elist.tail == 0);
    CHECK(ctx->idxstack.pushed == 0);
    CHECK(ctx->idxstack.pulled == 0);
    CHECK(ctx->ecaterror == FALSE);
    CHECK(ctx->DCtime == 0);

    parcel = ec_malloc_parcel(ctx);
    CHECK(parcel != NULL);
    if(parcel != NULL)
    {
      CHECK(parcel->context == ctx);
      CHECK(parcel->thread != NULL);
      CHECK(!ec_thread_is_active(parcel));
      CHECK(*parcel->wkc == 0);
      CHECK(*parcel->cycletime == 0);
      CHECK(*parcel->dorun == FALSE);
      CHECK(*parcel->isprocess == FALSE);
      ec_free_parcel(parcel);
    }
    ec_free_context(ctx);
  }

  CHECK(ec_redport(NULL) == NULL);
  ec_free_parcel(NULL);
  ec_free_context(NULL);
  ec_free_adapters_list(NULL);
}

#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
typedef struct
{
  const boolean * watch;
  boolean         stop_value;
  boolean *       exited;
} ec_parcel_guard_argt;

#if defined(_WIN32)
static DWORD WINAPI ec_parcel_guard_proc(LPVOID ptr)
{
  ec_parcel_guard_argt * arg = (ec_parcel_guard_argt *)ptr;

  while(ec_atomic_load_bool(arg->watch) != arg->stop_value)
  {
    Sleep(5);
  }
  ec_atomic_store_bool(arg->exited, TRUE);
  return 0;
}
#else
static void * ec_parcel_guard_proc(void * ptr)
{
  ec_parcel_guard_argt * arg = (ec_parcel_guard_argt *)ptr;
  struct timespec        step = { 0, 5000000L };

  while(ec_atomic_load_bool(arg->watch) != arg->stop_value)
  {
    (void)nanosleep(&step, NULL);
  }
  ec_atomic_store_bool(arg->exited, TRUE);
  return NULL;
}
#endif

static void test_ec_free_parcel_active_thread_guard(void)
{
  ecx_contextt * ctx = ec_malloc_context();
  ecx_parcelt *  parcel;

  CHECK(ctx != NULL);
  if(ctx == NULL)
  {
    return;
  }

  /* Subtest A: active thread respecting *parcel->dorun is stopped and waited
     for by ec_free_parcel() without requiring a prior ec_stop() call. */
  parcel = ec_malloc_parcel(ctx);
  CHECK(parcel != NULL);
  if(parcel != NULL)
  {
    boolean               exited = FALSE;
    ec_parcel_guard_argt  arg;
#if defined(_WIN32)
    HANDLE                helper;
#else
    pthread_t             helper;
    int                   rc;
#endif

    *parcel->dorun = TRUE;
    arg.watch = parcel->dorun;
    arg.stop_value = FALSE;
    arg.exited = &exited;
#if defined(_WIN32)
    helper = CreateThread(NULL, 0, ec_parcel_guard_proc, &arg, 0, NULL);
    CHECK(helper != NULL);
    if(helper != NULL)
    {
      *parcel->thread = helper;
      ec_free_parcel(parcel);
      CHECK(ec_atomic_load_bool(&exited) == TRUE);
    }
    else
    {
      ec_free_parcel(parcel);
    }
#else
    rc = pthread_create(&helper, NULL, ec_parcel_guard_proc, &arg);
    CHECK(rc == 0);
    if(rc == 0)
    {
      ec_thread_store(parcel, helper);
      ec_free_parcel(parcel);
      CHECK(ec_atomic_load_bool(&exited) == TRUE);
    }
    else
    {
      ec_free_parcel(parcel);
    }
#endif
  }

#if defined(_WIN32) || defined(DECOTOFUSOEM_HAVE_PTHREAD_CLOCKJOIN_NP) || defined(DECOTOFUSOEM_HAVE_PTHREAD_TIMEDJOIN_NP)
  /* Subtest B: hung thread ignoring *parcel->dorun times out in
     ec_free_parcel(); parcel must remain unfreed to avoid use-after-free,
     and once the thread finishes it can be waited on and freed cleanly. */
  parcel = ec_malloc_parcel(ctx);
  CHECK(parcel != NULL);
  if(parcel != NULL)
  {
    boolean               release = FALSE;
    boolean               exited = FALSE;
    ec_parcel_guard_argt  arg;
#if defined(_WIN32)
    HANDLE                helper;
#else
    pthread_t             helper;
    int                   rc;
#endif

    *parcel->dorun = TRUE;
    arg.watch = &release;
    arg.stop_value = TRUE;
    arg.exited = &exited;
#if defined(_WIN32)
    helper = CreateThread(NULL, 0, ec_parcel_guard_proc, &arg, 0, NULL);
    CHECK(helper != NULL);
    if(helper != NULL)
    {
      *parcel->thread = helper;
      ec_free_parcel(parcel);
      CHECK(parcel->context == ctx);
      CHECK(parcel->dorun != NULL);
      CHECK(ec_atomic_load_bool(parcel->dorun) == FALSE);
      CHECK(ec_thread_is_active(parcel));
      CHECK(ec_atomic_load_bool(&exited) == FALSE);

      ec_atomic_store_bool(&release, TRUE);
      CHECK(ec_wait_thread(parcel, 2000) == 1);
      CHECK(ec_atomic_load_bool(&exited) == TRUE);
      ec_free_parcel(parcel);
    }
    else
    {
      ec_free_parcel(parcel);
    }
#else
    rc = pthread_create(&helper, NULL, ec_parcel_guard_proc, &arg);
    CHECK(rc == 0);
    if(rc == 0)
    {
      ec_thread_store(parcel, helper);
      ec_free_parcel(parcel);
      CHECK(parcel->context == ctx);
      CHECK(parcel->dorun != NULL);
      CHECK(ec_atomic_load_bool(parcel->dorun) == FALSE);
      CHECK(ec_thread_is_active(parcel));
      CHECK(ec_atomic_load_bool(&exited) == FALSE);

      ec_atomic_store_bool(&release, TRUE);
      CHECK(ec_wait_thread(parcel, 2000) == 1);
      CHECK(ec_atomic_load_bool(&exited) == TRUE);
      ec_free_parcel(parcel);
    }
    else
    {
      ec_free_parcel(parcel);
    }
#endif
  }
#endif

  ec_free_context(ctx);
}
#endif

static void test_version_and_abi_introspection(void)
{
  CHECK(ec_version() != NULL);
  CHECK(strcmp(ec_version(), DECOTOFUSOEM_VERSION_STRING) == 0);
  CHECK(ec_sizeof_context() == sizeof(ecx_contextt));
  CHECK(ec_sizeof_parcel() == sizeof(ecx_parcelt));
  CHECK(ec_sizeof_slave() == sizeof(ec_slavet));
  CHECK(ec_sizeof_group() == sizeof(ec_groupt));
  CHECK(ec_max_slave() == EC_MAXSLAVE);
  CHECK(ec_max_group() == EC_MAXGROUP);
}

int main(void)
{
  test_ec_sync_cycletime_nonpositive();
  test_ec_sync_normal_pi();
  test_ec_sync_extreme_reftime_and_windup();
  test_ec_cycle_step();
#if defined(__linux__) || defined(_WIN32)
  test_ec_timespec_and_timer();
#endif
  test_atomic_helpers();
  test_context_and_parcel_zero_init();
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
  test_ec_free_parcel_active_thread_guard();
#endif
  test_version_and_abi_introspection();

  if(failures != 0)
  {
    fprintf(stderr, "decotofusoem_unit: %d failure(s)\n", failures);
    return 1;
  }
  printf("decotofusoem_unit: all tests passed\n");
  return 0;
}
