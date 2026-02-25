#include <types.h>
#include <printf.h>

#define WRITEBACK_INTERVAL_TICKS 500
#define WRITEBACK_MAX_BATCH     32

static uint64_t last_flush_time = 0;
static uint64_t total_flushes   = 0;
static uint64_t total_blocks_written = 0;
static int      writeback_enabled = 0;

void writeback_flush(void);

extern void buffer_cache_flush(void *write_fn);
extern int  page_cache_flush_all(void);
extern uint64_t lapic_timer_get_ticks(void);

void writeback_init(void)
{
    last_flush_time = 0;
    total_flushes = 0;
    total_blocks_written = 0;
    writeback_enabled = 1;

    kprintf("Writeback: Initialized (interval=%u ticks)\n", WRITEBACK_INTERVAL_TICKS);
}

void writeback_check(void)
{
    if (!writeback_enabled) return;

    uint64_t now = lapic_timer_get_ticks();

    if (now - last_flush_time >= WRITEBACK_INTERVAL_TICKS) {
        writeback_flush();
        last_flush_time = now;
    }
}

void writeback_flush(void)
{

    int pages_flushed = page_cache_flush_all();

    if (pages_flushed > 0) {
        total_blocks_written += pages_flushed;
    }

    total_flushes++;
}

void writeback_sync(void)
{
    writeback_flush();

}

void writeback_enable(void)
{
    writeback_enabled = 1;
}

void writeback_disable(void)
{

    writeback_flush();
    writeback_enabled = 0;
}

void writeback_get_stats(uint64_t *flushes, uint64_t *blocks)
{
    if (flushes) *flushes = total_flushes;
    if (blocks)  *blocks  = total_blocks_written;
}
