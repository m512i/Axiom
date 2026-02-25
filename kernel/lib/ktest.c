#include <ktest.h>
#include <log.h>
#include <printf.h>

static struct {
    const char *name;
    ktest_fn    fn;
} registered_suites[KTEST_MAX_SUITES];
static int num_suites = 0;

void ktest_begin(struct ktest_suite *s, const char *name)
{
    s->name   = name;
    s->total  = 0;
    s->passed = 0;
    s->failed = 0;
    LOG_INFO("KTEST", "--- %s ---", name);
}

void ktest_assert(struct ktest_suite *s, int condition,
                  const char *file, int line, const char *desc)
{
    s->total++;
    if (condition) {
        s->passed++;
        LOG_OK("KTEST", "  PASS: %s", desc);
    } else {
        s->failed++;
        LOG_ERROR("KTEST", "  FAIL: %s (%s:%d)", desc, file, line);
    }
}

int ktest_end(struct ktest_suite *s)
{
    if (s->failed == 0) {
        LOG_OK("KTEST", "%s: %d/%d passed", s->name, s->passed, s->total);
    } else {
        LOG_ERROR("KTEST", "%s: %d/%d passed (%d FAILED)",
                  s->name, s->passed, s->total, s->failed);
    }
    return s->failed;
}

void ktest_register(const char *name, ktest_fn fn)
{
    if (num_suites < KTEST_MAX_SUITES) {
        registered_suites[num_suites].name = name;
        registered_suites[num_suites].fn   = fn;
        num_suites++;
    }
}

void ktest_run_all(void)
{
    LOG_INFO("KTEST", "Running %d test suite(s)...", num_suites);

    int total_pass = 0, total_fail = 0;

    for (int i = 0; i < num_suites; i++) {
        registered_suites[i].fn();
    }

    LOG_INFO("KTEST", "All %d suite(s) executed", num_suites);
    (void)total_pass;
    (void)total_fail;
}
