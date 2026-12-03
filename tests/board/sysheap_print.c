// Board test build only (ztoit#29, tests/board/wifi_cycle.conf): prints the
// system heap's use every 10 s. The ESP32 WiFi driver allocates from it
// (CONFIG_ESP_WIFI_HEAP_SYSTEM), so a per-connect leak shows as `allocated`
// growing between the lines taken while the station is down.
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>

extern struct k_heap _system_heap;

static void run(void* a, void* b, void* c) {
  for (;;) {
    struct sys_memory_stats stats;
    sys_heap_runtime_stats_get(&_system_heap.heap, &stats);
    printk("SYSHEAP allocated %zu free %zu max %zu\n", stats.allocated_bytes, stats.free_bytes,
           stats.max_allocated_bytes);
    k_sleep(K_SECONDS(10));
  }
}
K_THREAD_DEFINE(sysheap_print, 1024, run, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);
