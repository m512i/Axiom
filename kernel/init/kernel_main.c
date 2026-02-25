#include <types.h>
#include <printf.h>
#include <log.h>
#include <panic.h>
#include <mm.h>
#include <sched.h>
#include <string.h>
#include <block.h>
#include <fat32.h>
#include <vfs.h>
#include <syscall.h>
#include <process.h>

extern void gdt_init(void);
extern void idt_init(void);
extern void tss_init(void);
extern void cpuid_init(void);

extern void pic_disable(void);
extern void lapic_init(uint64_t base_vaddr);
extern void ioapic_init(uint64_t base_vaddr);
extern void lapic_timer_init(uint32_t frequency_hz);

extern uint32_t multiboot2_parse(uint64_t mb2_info_addr);
extern struct mmap_entry *multiboot2_get_mmap(void);
extern uint32_t multiboot2_get_mmap_count(void);
extern uint64_t multiboot2_get_kernel_phys_start(void);
extern uint64_t multiboot2_get_kernel_phys_end(void);

extern void vga_init(void);
extern int  uart_init(uint16_t port, uint32_t baud_rate);
extern void kprintf_init(void (*vga_fn)(char), void (*uart_fn)(char));
extern void vga_putchar(char c);
extern void uart_putchar(char c);
extern void vga_set_color(uint8_t fg, uint8_t bg);
extern void vga_clear(void);
extern void pci_init(void);

extern void storage_init(void);

struct ramdisk;
extern struct ramdisk *ramdisk_create(uint64_t size_bytes, uint32_t sector_size);

extern void vfs_init(void);
extern void inode_cache_init(void);
extern void dentry_cache_init(void);
extern void buffer_cache_init(void);
extern void page_cache_init(void);
extern void mount_init(void);

extern void writeback_init(void);

extern const uint8_t _binary_build_bin_user_init_elf_start[];
extern const uint8_t _binary_build_bin_user_init_elf_end[];
extern const uint8_t _binary_build_bin_user_shell_elf_start[];
extern const uint8_t _binary_build_bin_user_shell_elf_end[];
extern const uint8_t _binary_build_bin_user_ls_elf_start[];
extern const uint8_t _binary_build_bin_user_ls_elf_end[];
extern const uint8_t _binary_build_bin_user_cat_elf_start[];
extern const uint8_t _binary_build_bin_user_cat_elf_end[];
extern const uint8_t _binary_build_bin_user_echo_elf_start[];
extern const uint8_t _binary_build_bin_user_echo_elf_end[];
extern const uint8_t _binary_build_bin_user_mkdir_elf_start[];
extern const uint8_t _binary_build_bin_user_mkdir_elf_end[];
extern const uint8_t _binary_build_bin_user_rmdir_elf_start[];
extern const uint8_t _binary_build_bin_user_rmdir_elf_end[];
extern const uint8_t _binary_build_bin_user_rm_elf_start[];
extern const uint8_t _binary_build_bin_user_rm_elf_end[];
extern const uint8_t _binary_build_bin_user_clear_elf_start[];
extern const uint8_t _binary_build_bin_user_clear_elf_end[];
extern const uint8_t _binary_build_bin_user_touch_elf_start[];
extern const uint8_t _binary_build_bin_user_touch_elf_end[];
extern const uint8_t _binary_build_bin_user_uname_elf_start[];
extern const uint8_t _binary_build_bin_user_uname_elf_end[];
extern const uint8_t _binary_build_bin_user_wc_elf_start[];
extern const uint8_t _binary_build_bin_user_wc_elf_end[];
extern const uint8_t _binary_build_bin_user_stat_elf_start[];
extern const uint8_t _binary_build_bin_user_stat_elf_end[];
extern const uint8_t _binary_build_bin_user_sync_elf_start[];
extern const uint8_t _binary_build_bin_user_sync_elf_end[];

#define LAPIC_DEFAULT_BASE  0xFEE00000ULL
#define IOAPIC_DEFAULT_BASE 0xFEC00000ULL

static void test_thread_func(void *arg)
{
    uint64_t id = (uint64_t)arg;
    LOG_OK("TEST", "Thread %lu running (arg passed correctly)", id);

    for (volatile int i = 0; i < 500000; i++);

    LOG_OK("TEST", "Thread %lu completed", id);
    thread_exit();
}

static void test_scheduler(void)
{
    LOG_INFO("TEST", "--- Scheduler & Context Switch Test ---");

    uint64_t t1 = thread_create(test_thread_func, (void *)1, "test_1");
    uint64_t t2 = thread_create(test_thread_func, (void *)2, "test_2");
    uint64_t t3 = thread_create(test_thread_func, (void *)3, "test_3");

    if (t1 && t2 && t3) {
        LOG_OK("TEST", "Created 3 test threads (TIDs: %lu, %lu, %lu)", t1, t2, t3);
    } else {
        LOG_ERROR("TEST", "Failed to create test threads");
    }
}

static void test_pmm(void)
{
    LOG_INFO("TEST", "--- PMM Allocation Test ---");

    uint64_t free_before = pmm_get_free_frames();

    uint64_t f1 = pmm_alloc_frame();
    uint64_t f2 = pmm_alloc_frame();
    uint64_t f3 = pmm_alloc_frame();

    if (f1 && f2 && f3) {
        LOG_OK("TEST", "Single alloc: f1=0x%lx f2=0x%lx f3=0x%lx", f1, f2, f3);
    } else {
        LOG_ERROR("TEST", "Single frame allocation failed");
        return;
    }

    pmm_free_frame(f2);
    pmm_free_frame(f1);
    pmm_free_frame(f3);

    uint64_t free_after_single = pmm_get_free_frames();
    if (free_after_single == free_before) {
        LOG_OK("TEST", "Single alloc/free: balanced (%lu frames)", free_before);
    } else {
        LOG_WARN("TEST", "Frame leak: before=%lu after=%lu", free_before, free_after_single);
    }

    uint64_t contig = pmm_alloc_frames(4);
    if (contig) {
        LOG_OK("TEST", "Contiguous 4-frame alloc at 0x%lx", contig);
        pmm_free_frames(contig, 4);
    } else {
        LOG_ERROR("TEST", "Contiguous 4-frame allocation failed");
    }

    #define FRAG_COUNT 16
    uint64_t frames[FRAG_COUNT];
    for (int i = 0; i < FRAG_COUNT; i++) {
        frames[i] = pmm_alloc_frame();
    }

    for (int i = 1; i < FRAG_COUNT; i += 2) {
        pmm_free_frame(frames[i]);
    }

    uint64_t frag_contig = pmm_alloc_frames(2);
    if (frag_contig) {
        LOG_OK("TEST", "Contiguous alloc after fragmentation: 0x%lx", frag_contig);
        pmm_free_frames(frag_contig, 2);
    } else {
        LOG_WARN("TEST", "Contiguous alloc failed under fragmentation (expected)");
    }

    for (int i = 0; i < FRAG_COUNT; i += 2) {
        pmm_free_frame(frames[i]);
    }

    uint64_t free_final = pmm_get_free_frames();
    if (free_final == free_before) {
        LOG_OK("TEST", "PMM test passed: all frames returned (%lu free)", free_final);
    } else {
        LOG_ERROR("TEST", "PMM leak: expected %lu free, got %lu", free_before, free_final);
    }
}

static void test_heap(void)
{
    LOG_INFO("TEST", "--- Heap Stress Test ---");

    void *p1 = kmalloc(64);
    void *p2 = kmalloc(128);
    void *p3 = kmalloc(256);

    if (p1 && p2 && p3) {
        LOG_OK("TEST", "Basic alloc: 64B=%p 128B=%p 256B=%p", p1, p2, p3);
    } else {
        LOG_ERROR("TEST", "Basic heap allocation failed");
        return;
    }

    memset(p1, 0xAA, 64);
    memset(p2, 0xBB, 128);
    memset(p3, 0xCC, 256);

    uint8_t *check = (uint8_t *)p1;
    int ok = 1;
    for (int i = 0; i < 64; i++) {
        if (check[i] != 0xAA) { ok = 0; break; }
    }
    if (ok) {
        LOG_OK("TEST", "Memory write/verify passed");
    } else {
        LOG_ERROR("TEST", "Memory corruption detected");
    }

    kfree(p2);
    kfree(p1);
    kfree(p3);

    #define STRESS_ROUNDS 100
    int failures = 0;
    for (int i = 0; i < STRESS_ROUNDS; i++) {
        uint64_t size = 16 + (i * 7) % 512;
        void *p = kmalloc(size);
        if (!p) {
            failures++;
            continue;
        }
        memset(p, (uint8_t)i, size > 64 ? 64 : size);
        kfree(p);
    }

    if (failures == 0) {
        LOG_OK("TEST", "Heap stress: %d alloc/free cycles passed", STRESS_ROUNDS);
    } else {
        LOG_WARN("TEST", "Heap stress: %d/%d failures", failures, STRESS_ROUNDS);
    }

    void *r = kmalloc(32);
    if (r) {
        memset(r, 0x55, 32);
        void *r2 = krealloc(r, 128);
        if (r2) {
            check = (uint8_t *)r2;
            ok = 1;
            for (int i = 0; i < 32; i++) {
                if (check[i] != 0x55) { ok = 0; break; }
            }
            if (ok) {
                LOG_OK("TEST", "krealloc: data preserved after 32B -> 128B");
            } else {
                LOG_ERROR("TEST", "krealloc: data corruption");
            }
            kfree(r2);
        } else {
            LOG_ERROR("TEST", "krealloc failed");
            kfree(r);
        }
    }
}

static void test_block_device(void)
{
    LOG_INFO("TEST", "--- Block Device Test ---");

    struct block_device *dev = block_get(0);
    if (!dev) {
        LOG_WARN("TEST", "No block devices available, skipping test");
        return;
    }

    LOG_INFO("TEST", "Testing device '%s' (%lu sectors, %u B/sect)",
             dev->name, dev->total_sectors, dev->sector_size);

    uint32_t ss = dev->sector_size;
    uint8_t *write_buf = (uint8_t *)kmalloc(ss);
    uint8_t *read_buf  = (uint8_t *)kmalloc(ss);
    if (!write_buf || !read_buf) {
        LOG_ERROR("TEST", "Failed to allocate test buffers");
        if (write_buf) kfree(write_buf);
        if (read_buf)  kfree(read_buf);
        return;
    }

    uint64_t test_lba = dev->total_sectors > 1024 ? 1024 : 0;

    memset(read_buf, 0, ss);
    if (block_read(dev, test_lba, 1, read_buf) == 0) {
        LOG_OK("TEST", "Read sector %lu: first bytes = %02x %02x %02x %02x",
               test_lba, read_buf[0], read_buf[1], read_buf[2], read_buf[3]);
    } else {
        LOG_ERROR("TEST", "Failed to read sector %lu", test_lba);
        kfree(write_buf);
        kfree(read_buf);
        return;
    }

    for (uint32_t i = 0; i < ss; i++) {
        write_buf[i] = (uint8_t)(0xA5 ^ (i & 0xFF));
    }

    if (block_write(dev, test_lba, 1, write_buf) == 0) {
        LOG_OK("TEST", "Wrote test pattern to sector %lu", test_lba);
    } else {
        LOG_ERROR("TEST", "Failed to write sector %lu", test_lba);
        kfree(write_buf);
        kfree(read_buf);
        return;
    }

    memset(read_buf, 0, ss);
    if (block_read(dev, test_lba, 1, read_buf) == 0) {
        int match = 1;
        for (uint32_t i = 0; i < ss; i++) {
            if (read_buf[i] != write_buf[i]) { match = 0; break; }
        }
        if (match) {
            LOG_OK("TEST", "Block device read-back verified (%u bytes match)", ss);
        } else {
            LOG_ERROR("TEST", "Block device read-back MISMATCH");
        }
    } else {
        LOG_ERROR("TEST", "Failed to read-back sector %lu", test_lba);
    }

    if (block_flush(dev) == 0) {
        LOG_OK("TEST", "Block device flush succeeded");
    }

    kfree(write_buf);
    kfree(read_buf);
}

static void test_filesystem(void)
{
    LOG_INFO("TEST", "--- Filesystem Test ---");

    int fd = vfs_open("/hello.txt", VFS_O_CREAT | VFS_O_RDWR);
    if (fd < 0) {
        LOG_WARN("TEST", "VFS not mounted or open failed, skipping FS test");
        return;
    }
    LOG_OK("TEST", "Created /hello.txt (fd=%d)", fd);

    const char *msg = "Hello from Axiom OS!";
    int64_t written = vfs_write(fd, msg, strlen(msg));
    if (written == (int64_t)strlen(msg)) {
        LOG_OK("TEST", "Wrote %ld bytes to /hello.txt", written);
    } else {
        LOG_ERROR("TEST", "Write returned %ld (expected %lu)", written, strlen(msg));
    }

    int64_t pos = vfs_seek(fd, 0, VFS_SEEK_SET);
    if (pos == 0) {
        LOG_OK("TEST", "Seek to beginning succeeded");
    } else {
        LOG_ERROR("TEST", "Seek returned %ld", pos);
    }

    char buf[64];
    memset(buf, 0, sizeof(buf));
    int64_t rd = vfs_read(fd, buf, sizeof(buf));
    if (rd == (int64_t)strlen(msg) && strcmp(buf, msg) == 0) {
        LOG_OK("TEST", "Read-back verified: \"%s\"", buf);
    } else {
        LOG_ERROR("TEST", "Read-back mismatch (rd=%ld)", rd);
    }

    vfs_close(fd);
    LOG_OK("TEST", "Closed /hello.txt");

    fd = vfs_open("/hello.txt", VFS_O_RDONLY);
    if (fd >= 0) {
        memset(buf, 0, sizeof(buf));
        rd = vfs_read(fd, buf, sizeof(buf));
        if (rd == (int64_t)strlen(msg) && strcmp(buf, msg) == 0) {
            LOG_OK("TEST", "Re-open read verified: \"%s\"", buf);
        } else {
            LOG_ERROR("TEST", "Re-open read mismatch (rd=%ld)", rd);
        }
        vfs_close(fd);
    } else {
        LOG_ERROR("TEST", "Failed to re-open /hello.txt");
    }

    fd = vfs_open("/data.bin", VFS_O_CREAT | VFS_O_RDWR);
    if (fd >= 0) {
        uint8_t pattern[128];
        for (int i = 0; i < 128; i++) pattern[i] = (uint8_t)(i & 0xFF);
        written = vfs_write(fd, pattern, 128);
        if (written == 128) {
            LOG_OK("TEST", "Wrote 128-byte pattern to /data.bin");
        }
        vfs_close(fd);
    }

    {
        struct vfs_stat st;
        int ret = vfs_stat("/", &st);
        if (ret == 0 && st.type == VFS_DIRECTORY) {
            LOG_OK("TEST", "vfs_stat('/') = directory");
        }
    }

    fd = vfs_open("/", VFS_O_RDONLY);
    if (fd >= 0) {
        struct vfs_dirent de;
        int count = 0;
        LOG_INFO("TEST", "Directory listing of /:");
        while (vfs_readdir(fd, &de) == 0) {
            LOG_INFO("TEST", "  %s %s (%lu bytes)",
                     (de.type == VFS_DIRECTORY) ? "[DIR]" : "     ",
                     de.name, de.size);
            count++;
        }
        LOG_OK("TEST", "Found %d entries in /", count);
        vfs_close(fd);
    }

    vfs_sync();
    writeback_sync();
    LOG_OK("TEST", "vfs_sync + writeback_sync completed (fsync path)");
}

static volatile int concurrent_fs_done[3] = { 0, 0, 0 };

static void concurrent_fs_worker(void *arg)
{
    int id = (int)(uint64_t)arg;
    char filename[16];
    ksprintf(filename, "/smp%d.txt", id);

    int fd = vfs_open(filename, VFS_O_CREAT | VFS_O_RDWR);
    if (fd < 0) {
        LOG_ERROR("TEST", "SMP worker %d: open failed", id);
        concurrent_fs_done[id] = -1;
        return;
    }

    char buf[64];
    ksprintf(buf, "SMP thread %d was here!", id);
    vfs_write(fd, buf, strlen(buf));

    vfs_seek(fd, 0, VFS_SEEK_SET);
    char rbuf[64];
    memset(rbuf, 0, sizeof(rbuf));
    vfs_read(fd, rbuf, sizeof(rbuf) - 1);
    vfs_close(fd);

    if (strcmp(rbuf, buf) == 0) {
        concurrent_fs_done[id] = 1;
    } else {
        concurrent_fs_done[id] = -1;
    }
}

static void test_concurrent_fs(void)
{
    LOG_INFO("TEST", "--- Concurrent FS Test (SMP) ---");

    concurrent_fs_done[0] = 0;
    concurrent_fs_done[1] = 0;
    concurrent_fs_done[2] = 0;

    uint64_t t1 = thread_create(concurrent_fs_worker, (void *)0, "fs_worker_0");
    uint64_t t2 = thread_create(concurrent_fs_worker, (void *)1, "fs_worker_1");
    uint64_t t3 = thread_create(concurrent_fs_worker, (void *)2, "fs_worker_2");

    if (!t1 || !t2 || !t3) {
        LOG_ERROR("TEST", "Failed to create concurrent FS test threads");
        return;
    }

    for (int i = 0; i < 300; i++) {
        if (concurrent_fs_done[0] && concurrent_fs_done[1] && concurrent_fs_done[2])
            break;

        extern void scheduler_yield(void);
        scheduler_yield();
    }

    int pass = 1;
    for (int i = 0; i < 3; i++) {
        if (concurrent_fs_done[i] != 1) {
            LOG_ERROR("TEST", "Concurrent FS worker %d failed (status=%d)",
                      i, concurrent_fs_done[i]);
            pass = 0;
        }
    }

    if (pass) {
        LOG_OK("TEST", "Concurrent FS test passed (3 threads, 3 files)");
    }
}

static void print_banner(void)
{
    vga_set_color(0xB, 0x0);
    kprintf("\n");
    vga_set_color(0x8, 0x0);
    kprintf("  Kernel v0.1.0\n");
    vga_set_color(0x7, 0x0);
    kprintf("\n");
}

void kernel_main(uint64_t mb2_info_addr)
{

    uart_init(0x3F8, 115200);
    vga_init();
    kprintf_init(vga_putchar, uart_putchar);

    print_banner();

    LOG_INFO("BOOT", "Parsing Multiboot2 info...");
    multiboot2_parse(mb2_info_addr);

    LOG_INFO("CPU", "Initializing GDT...");
    gdt_init();
    LOG_INFO("CPU", "Initializing IDT...");
    idt_init();
    LOG_INFO("CPU", "Initializing TSS...");
    tss_init();
    LOG_INFO("CPU", "Detecting CPU features...");
    cpuid_init();
    LOG_OK("CPU", "CPU tables ready");

    LOG_INFO("APIC", "Disabling legacy PIC...");
    pic_disable();
    LOG_INFO("APIC", "Initializing Local APIC...");
    lapic_init(LAPIC_DEFAULT_BASE);
    LOG_INFO("APIC", "Initializing IO APIC...");
    ioapic_init(IOAPIC_DEFAULT_BASE);
    LOG_OK("APIC", "Interrupt controllers ready");

    LOG_INFO("MM", "Initializing Physical Memory Manager...");
    {
        struct mmap_entry *mmap = multiboot2_get_mmap();
        uint32_t count = multiboot2_get_mmap_count();
        uint64_t kstart = multiboot2_get_kernel_phys_start();
        uint64_t kend   = multiboot2_get_kernel_phys_end();
        if (count > 0) {
            pmm_init(mmap, count, kstart, kend);
        } else {
            LOG_ERROR("MM", "No memory map available - PMM not initialized");
        }
    }

    LOG_INFO("MM", "Initializing paging...");
    paging_init();
    LOG_INFO("MM", "Initializing VMM...");
    vmm_init();
    LOG_INFO("MM", "Initializing kernel heap...");
    heap_init();
    LOG_OK("MM", "Memory subsystem ready");

    LOG_INFO("PCI", "Enumerating PCI devices...");
    pci_init();

    storage_init();

    LOG_INFO("FS", "Initializing VFS...");
    vfs_init();
    mount_init();
    inode_cache_init();
    dentry_cache_init();
    LOG_INFO("FS", "Initializing caches...");
    buffer_cache_init();
    page_cache_init();

    fat32_register();

    {
        extern int block_cache_read(void *, uint64_t, uint32_t, void *);
        extern int block_cache_write(void *, uint64_t, uint32_t, const void *);

        int root_mounted = 0;

        struct block_device *nvme = block_find("nvme0n1");
        if (nvme) {
            int nparts = partition_scan(nvme);

            if (nparts <= 0) {
                LOG_INFO("FS", "No partitions on NVMe, creating MBR...");
                if (partition_create_mbr(nvme, 0x0C) == 0) {
                    nparts = partition_scan(nvme);
                }
            }

            if (nparts > 0) {
                struct block_device *part = block_find("nvme0n1p1");
                if (part) {
                    fat32_set_block_ops((block_read_fn)block_cache_read,
                                         (block_write_fn)block_cache_write);

                    if (fat32_probe(part) != 0) {
                        LOG_INFO("FS", "No FAT32 on nvme0n1p1, formatting...");
                        fat32_format(part, (block_read_fn)block_cache_read,
                                      (block_write_fn)block_cache_write,
                                      part->total_sectors, part->sector_size);
                    }

                    if (mount_device("/", part) == 0) {
                        LOG_OK("FS", "Root filesystem mounted on NVMe (nvme0n1p1)");
                        root_mounted = 1;
                    } else {
                        LOG_ERROR("FS", "Failed to mount NVMe partition");
                    }
                }
            }
        }

        if (!root_mounted) {
            LOG_WARN("FS", "NVMe not available, falling back to RAM disk");
            struct ramdisk *rd = ramdisk_create(2 * 1024 * 1024, 512);
            if (rd) {
                struct block_device *rd_dev = block_find("ram0");
                if (rd_dev) {
                    if (fat32_format(rd_dev, (block_read_fn)block_cache_read,
                                      (block_write_fn)block_cache_write,
                                      rd_dev->total_sectors, rd_dev->sector_size) == 0) {
                        if (mount_device("/", rd_dev) == 0) {
                            LOG_OK("FS", "Root filesystem mounted on RAM disk");
                            root_mounted = 1;
                        }
                    }
                }
            }
            if (!root_mounted) {
                LOG_ERROR("FS", "Failed to mount any root filesystem!");
            }
        }
    }

    LOG_OK("FS", "Filesystem layer ready");

    LOG_INFO("SCHED", "Initializing scheduler...");
    scheduler_init();

    LOG_INFO("FS", "Initializing write-back...");
    writeback_init();

    LOG_INFO("SYSC", "Initializing syscall interface...");
    syscall_init();
    LOG_INFO("PROC", "Initializing process subsystem...");
    process_init();

    LOG_INFO("MM", "Initializing VM subsystem...");
    {
        extern void vm_buddy_init(void);
        extern void swap_init(void);
        vm_buddy_init();
        swap_init();
    }

    LOG_INFO("SMP", "Initializing SMP...");
    {
        extern void smp_init(uint8_t *apic_ids, uint32_t num_cpus);

        uint8_t apic_ids[] = { 0, 1 };
        uint32_t num_cpus = 2;
        smp_init(apic_ids, num_cpus);
    }

    LOG_INFO("DEV", "Initializing device drivers...");
    {

        extern void kbd_init(void);
        kbd_init();

        extern void devfs_init(void);
        devfs_init();

        extern int e1000_init(uint64_t bar0_phys, uint8_t irq_line);
        extern int pci_find_device_bdf(uint8_t class_code, uint8_t subclass,
                                        uint8_t *bus, uint8_t *dev, uint8_t *func);
        extern int pci_find_device_id_bdf(uint16_t vendor, uint16_t device,
                                           uint8_t *bus, uint8_t *dev, uint8_t *func);
        extern uint64_t pci_get_bar(uint8_t bus, uint8_t dev, uint8_t func, int bar);
        extern void pci_enable_bus_mastering(uint8_t bus, uint8_t dev, uint8_t func);
        extern uint8_t pci_read8(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset);
        {
            uint8_t nic_bus, nic_dev, nic_func;
            if (pci_find_device_id_bdf(0x8086, 0x100E,
                                        &nic_bus, &nic_dev, &nic_func) == 0) {
                uint64_t bar0 = pci_get_bar(nic_bus, nic_dev, nic_func, 0);
                pci_enable_bus_mastering(nic_bus, nic_dev, nic_func);
                uint8_t irq = pci_read8(nic_bus, nic_dev, nic_func, 0x3C);
                e1000_init(bar0, irq);
            }
        }

        extern int nvme_irq_init(uint8_t bus, uint8_t dev, uint8_t func);
        {
            uint8_t nvme_bus, nvme_dev, nvme_func;
            if (pci_find_device_bdf(0x01, 0x08,
                                     &nvme_bus, &nvme_dev, &nvme_func) == 0) {
                nvme_irq_init(nvme_bus, nvme_dev, nvme_func);
            }
        }
    }
    LOG_OK("DEV", "Device drivers ready");

    LOG_INFO("TIMER", "Starting LAPIC timer at 100 Hz...");
    lapic_timer_init(100);

    LOG_INFO("SCHED", "Starting scheduler...");
    scheduler_start();

    __asm__ volatile ("sti");

    LOG_INFO("TEST", "Running kernel self-tests...");
    test_pmm();
    test_heap();
    test_block_device();
    test_filesystem();
    test_scheduler();
    test_concurrent_fs();

    {
        extern void ktest_regression_run(void);
        ktest_regression_run();
    }

    {
        extern void heap_stats(void);
        heap_stats();
    }

    vga_set_color(0xA, 0x0);
    kprintf("\n  === Axiom OS Ready ===\n\n");
    vga_set_color(0x7, 0x0);

    LOG_OK("KERN", "All subsystems initialized");

    LOG_INFO("PROC", "Installing user programs to /bin...");
    {
        extern int vfs_open(const char *path, int flags);
        extern int vfs_close(int fd);
        extern int64_t vfs_write(int fd, const void *buffer, uint64_t size);
        extern int vfs_mkdir(const char *path);

        if (vfs_mkdir("/bin") != 0) {
            LOG_ERROR("PROC", "Failed to create /bin directory");
        }

        struct {
            const char *path;
            const uint8_t *start;
            const uint8_t *end;
        } programs[] = {
            { "/bin/init",  _binary_build_bin_user_init_elf_start,
                            _binary_build_bin_user_init_elf_end },
            { "/bin/sh",    _binary_build_bin_user_shell_elf_start,
                            _binary_build_bin_user_shell_elf_end },
            { "/bin/ls",    _binary_build_bin_user_ls_elf_start,
                            _binary_build_bin_user_ls_elf_end },
            { "/bin/cat",   _binary_build_bin_user_cat_elf_start,
                            _binary_build_bin_user_cat_elf_end },
            { "/bin/echo",  _binary_build_bin_user_echo_elf_start,
                            _binary_build_bin_user_echo_elf_end },
            { "/bin/mkdir", _binary_build_bin_user_mkdir_elf_start,
                            _binary_build_bin_user_mkdir_elf_end },
            { "/bin/rm",    _binary_build_bin_user_rm_elf_start,
                            _binary_build_bin_user_rm_elf_end },
            { "/bin/rmdir", _binary_build_bin_user_rmdir_elf_start,
                            _binary_build_bin_user_rmdir_elf_end },
            { "/bin/clear", _binary_build_bin_user_clear_elf_start,
                            _binary_build_bin_user_clear_elf_end },
            { "/bin/touch", _binary_build_bin_user_touch_elf_start,
                            _binary_build_bin_user_touch_elf_end },
            { "/bin/uname", _binary_build_bin_user_uname_elf_start,
                            _binary_build_bin_user_uname_elf_end },
            { "/bin/wc",    _binary_build_bin_user_wc_elf_start,
                            _binary_build_bin_user_wc_elf_end },
            { "/bin/stat",  _binary_build_bin_user_stat_elf_start,
                            _binary_build_bin_user_stat_elf_end },
            { "/bin/sync",  _binary_build_bin_user_sync_elf_start,
                            _binary_build_bin_user_sync_elf_end },
        };
        int nprog = (int)(sizeof(programs) / sizeof(programs[0]));

        for (int i = 0; i < nprog; i++) {
            uint64_t sz = (uint64_t)(programs[i].end - programs[i].start);
            int fd = vfs_open(programs[i].path, 0x0242);
            if (fd >= 0) {
                vfs_write(fd, programs[i].start, sz);
                vfs_close(fd);
                LOG_OK("PROC", "Installed %s (%lu bytes)", programs[i].path, sz);
            } else {
                LOG_ERROR("PROC", "Failed to install %s", programs[i].path);
            }
        }
    }

    LOG_INFO("PROC", "Launching init process...");
    {

        extern int log_serial_only;
        log_serial_only = 1;

        vga_clear();
        vga_set_color(0x7, 0x0);
        const uint8_t *elf = _binary_build_bin_user_init_elf_start;
        uint64_t elf_size = (uint64_t)(_binary_build_bin_user_init_elf_end -
                                        _binary_build_bin_user_init_elf_start);
        int ret = process_spawn(elf, elf_size, "init");
        if (ret != 0) {
            LOG_ERROR("PROC", "Failed to spawn init process");
        }
    }

    LOG_INFO("KERN", "Entering idle loop");
    while (1) {
        __asm__ volatile ("hlt");
    }
}
