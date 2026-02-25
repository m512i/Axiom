#include <cpuid.h>
#include <types.h>
#include <printf.h>

struct cpuid_result {
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
};

static struct {
    char vendor[13];
    char brand[49];
    uint32_t max_standard_leaf;
    uint32_t max_extended_leaf;
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    uint32_t features_ecx;
    uint32_t features_edx;
    uint32_t ext_features_ecx;
    uint32_t ext_features_edx;
} cpu_info;

static void cpuid_query(uint32_t leaf, uint32_t subleaf, struct cpuid_result *out)
{
    __asm__ volatile (
        "cpuid"
        : "=a"(out->eax), "=b"(out->ebx), "=c"(out->ecx), "=d"(out->edx)
        : "a"(leaf), "c"(subleaf)
    );
}

void cpuid_init(void)
{
    struct cpuid_result res;

    cpuid_query(0, 0, &res);
    cpu_info.max_standard_leaf = res.eax;

    *(uint32_t *)&cpu_info.vendor[0] = res.ebx;
    *(uint32_t *)&cpu_info.vendor[4] = res.edx;
    *(uint32_t *)&cpu_info.vendor[8] = res.ecx;
    cpu_info.vendor[12] = '\0';

    if (cpu_info.max_standard_leaf >= 1) {
        cpuid_query(1, 0, &res);

        cpu_info.stepping = res.eax & 0x0F;
        cpu_info.model    = (res.eax >> 4) & 0x0F;
        cpu_info.family   = (res.eax >> 8) & 0x0F;

        if (cpu_info.family == 0x0F) {
            cpu_info.family += (res.eax >> 20) & 0xFF;
        }
        if (cpu_info.family == 0x06 || cpu_info.family == 0x0F) {
            cpu_info.model += ((res.eax >> 16) & 0x0F) << 4;
        }

        cpu_info.features_ecx = res.ecx;
        cpu_info.features_edx = res.edx;
    }

    cpuid_query(0x80000000, 0, &res);
    cpu_info.max_extended_leaf = res.eax;

    if (cpu_info.max_extended_leaf >= 0x80000001) {
        cpuid_query(0x80000001, 0, &res);
        cpu_info.ext_features_ecx = res.ecx;
        cpu_info.ext_features_edx = res.edx;
    }

    if (cpu_info.max_extended_leaf >= 0x80000004) {
        for (uint32_t i = 0; i < 3; i++) {
            cpuid_query(0x80000002 + i, 0, &res);
            *(uint32_t *)&cpu_info.brand[i * 16 + 0]  = res.eax;
            *(uint32_t *)&cpu_info.brand[i * 16 + 4]  = res.ebx;
            *(uint32_t *)&cpu_info.brand[i * 16 + 8]  = res.ecx;
            *(uint32_t *)&cpu_info.brand[i * 16 + 12] = res.edx;
        }
        cpu_info.brand[48] = '\0';
    }
}

int cpuid_has_apic(void)     { return (cpu_info.features_edx >> 9)  & 1; }
int cpuid_has_msr(void)      { return (cpu_info.features_edx >> 5)  & 1; }
int cpuid_has_sse(void)      { return (cpu_info.features_edx >> 25) & 1; }
int cpuid_has_sse2(void)     { return (cpu_info.features_edx >> 26) & 1; }
int cpuid_has_sse3(void)     { return (cpu_info.features_ecx >> 0)  & 1; }
int cpuid_has_avx(void)      { return (cpu_info.features_ecx >> 28) & 1; }
int cpuid_has_x2apic(void)   { return (cpu_info.features_ecx >> 21) & 1; }
int cpuid_has_tsc(void)      { return (cpu_info.features_edx >> 4)  & 1; }
int cpuid_has_pae(void)      { return (cpu_info.features_edx >> 6)  & 1; }

int cpuid_has_long_mode(void) { return (cpu_info.ext_features_edx >> 29) & 1; }
int cpuid_has_nx(void)        { return (cpu_info.ext_features_edx >> 20) & 1; }
int cpuid_has_1gb_pages(void) { return (cpu_info.ext_features_edx >> 26) & 1; }

const char *cpuid_vendor(void) { return cpu_info.vendor; }
const char *cpuid_brand(void)  { return cpu_info.brand; }

void cpuid_print_info(void)
{
    kprintf("CPU: %s\n", cpu_info.brand);
    kprintf("  Vendor: %s\n", cpu_info.vendor);
    kprintf("  Family: %u  Model: %u  Stepping: %u\n",
            cpu_info.family, cpu_info.model, cpu_info.stepping);
    kprintf("  Features: ");
    if (cpuid_has_apic())      kprintf("APIC ");
    if (cpuid_has_x2apic())    kprintf("x2APIC ");
    if (cpuid_has_sse())       kprintf("SSE ");
    if (cpuid_has_sse2())      kprintf("SSE2 ");
    if (cpuid_has_avx())       kprintf("AVX ");
    if (cpuid_has_nx())        kprintf("NX ");
    if (cpuid_has_1gb_pages()) kprintf("1GB-Pages ");
    kprintf("\n");
}
