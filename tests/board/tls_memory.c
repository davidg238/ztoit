// Board test build only (ztoit#79, tests/board/tls_memory.conf): prints the C heap's use and
// peak, and the least stack the VM's TLS thread had left, whenever one of them gets worse.
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>

extern int malloc_runtime_stats_get(struct sys_memory_stats* stats);

static size_t least_stack = SIZE_MAX;

static void look(const struct k_thread* thread, void* unused) {
  size_t left;
  if (strcmp(k_thread_name_get((k_tid_t)thread), "TLS") != 0) return;
  if (k_thread_stack_space_get(thread, &left) == 0 && left < least_stack) least_stack = left;
}

static void run(void* a, void* b, void* c) {
  size_t peak = 0;
  size_t stack = SIZE_MAX;
  for (;;) {
    struct sys_memory_stats stats;
    malloc_runtime_stats_get(&stats);
    k_thread_foreach_unlocked(look, NULL);
    if (stats.max_allocated_bytes > peak || least_stack < stack) {
      peak = stats.max_allocated_bytes;
      stack = least_stack;
      printk("TLS-MEMORY C heap now %zu peak %zu of %zu, TLS stack left %d\n", stats.allocated_bytes, peak,
             stats.allocated_bytes + stats.free_bytes, stack == SIZE_MAX ? -1 : (int)stack);
    }
    k_sleep(K_MSEC(100));
  }
}
K_THREAD_DEFINE(tls_memory, 1024, run, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO - 1, 0, 0);
