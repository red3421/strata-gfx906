// shim.cpp — amdhip64_7.dll replacement for the modded MI50 (gfx906 / "Radeon Pro Vega II").
//
// The ROCm 10.2 wheel runtime (rocPAL) cannot enumerate the modded card through the
// 2024-08 WDDM driver (hipErrorNoDevice, Pal::CreatePlatform failed), but the driver's
// own HIP runtime (amdhip64.dll v10.0.3584.0, HIP 5.7 era) enumerates it fine.
// This shim is linked as amdhip64_7.dll; every other export is forwarded to the copied
// driver runtime (amdhip64_driver.dll) via shim.def. Only the ABI-breaking pieces are
// implemented here:
//   - hipGetDeviceProperties / hipGetDevicePropertiesR0600: the driver runtime fills the
//     old (R0000) struct layout, so the HIP 7 struct is rebuilt field-by-field from the
//     attribute API; gcnArchName is recovered by scanning the old-struct buffer for "gfx".
//   - hipExtGetLastError: HIP 6+ only; forwarded to the driver's hipGetLastError.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <hip/hip_runtime_api.h>
#include <cstring>
#include <cstdio>

typedef int  (*fn_init_t)(unsigned);
typedef int  (*fn_props_raw_t)(void *, int);
typedef int  (*fn_attr_t)(int *, int, int);
typedef int  (*fn_name_t)(char *, int, int);
typedef int  (*fn_meminfo_t)(size_t *, size_t *, int);
typedef int  (*fn_lasterror_t)(void);

static HMODULE g_drv = nullptr;
static fn_init_t      s_init      = nullptr;
static fn_props_raw_t s_props     = nullptr;
static fn_attr_t      s_attr      = nullptr;
static fn_name_t      s_name      = nullptr;
static fn_meminfo_t   s_meminfo   = nullptr;
static fn_lasterror_t s_lasterr   = nullptr;

static void ensure() {
    if (g_drv) return;
    g_drv = LoadLibraryA("amdhip64_driver.dll");   // copy of the driver runtime, same dir
    if (!g_drv) g_drv = LoadLibraryA("amdhip64.dll"); // PATH fallback (DriverStore dir)
    if (!g_drv) return;
    s_init    = (fn_init_t)GetProcAddress(g_drv, "hipInit");
    s_props   = (fn_props_raw_t)GetProcAddress(g_drv, "hipGetDeviceProperties");
    s_attr    = (fn_attr_t)GetProcAddress(g_drv, "hipDeviceGetAttribute");
    s_name    = (fn_name_t)GetProcAddress(g_drv, "hipDeviceGetName");
    s_meminfo = (fn_meminfo_t)GetProcAddress(g_drv, "hipMemGetInfo");
    s_lasterr = (fn_lasterror_t)GetProcAddress(g_drv, "hipGetLastError");
}

// Attribute ids (HIP 7 wheel header numbering; append-only and stable across versions).
#define A_ECC_ENABLED                     0
#define A_ACCESS_POLICY_MAX_WINDOW        1
#define A_ASYNC_ENGINE_COUNT              2
#define A_CAN_MAP_HOST_MEMORY             3
#define A_CAN_USE_HOST_PTR_REG_MEM        4
#define A_CLOCK_RATE                      5
#define A_COMPUTE_MODE                    6
#define A_COMPUTE_PREEMPTION              7
#define A_CONCURRENT_KERNELS              8
#define A_CONCURRENT_MANAGED              9
#define A_COOPERATIVE_LAUNCH              10
#define A_COOPERATIVE_MULTI_DEV           11
#define A_DIRECT_MANAGED_FROM_HOST        13
#define A_GLOBAL_L1                       14
#define A_HOST_NATIVE_ATOMIC              15
#define A_INTEGRATED                      16
#define A_IS_MULTI_GPU_BOARD              17
#define A_KERNEL_EXEC_TIMEOUT             18
#define A_L2_CACHE_SIZE                   19
#define A_LOCAL_L1                        20
#define A_LUID                            21
#define A_LUID_NODE_MASK                  22
#define A_CC_MAJOR                        23
#define A_MANAGED_MEMORY                  24
#define A_MAX_BLOCKS_PER_MP               25
#define A_MAX_BLOCK_DIM_X                 26
#define A_MAX_BLOCK_DIM_Y                 27
#define A_MAX_BLOCK_DIM_Z                 28
#define A_MAX_GRID_DIM_X                  29
#define A_MAX_GRID_DIM_Y                  30
#define A_MAX_GRID_DIM_Z                  31
#define A_MAX_THREADS_DIM                 55
#define A_MAX_THREADS_PER_BLOCK           56
#define A_MAX_THREADS_PER_MP              57
#define A_MAX_PITCH                       58
#define A_MEMORY_BUS_WIDTH                59
#define A_MEMORY_CLOCK_RATE               60
#define A_CC_MINOR                        61
#define A_MULTI_GPU_BOARD_GROUP           62
#define A_MULTI_PROCESSOR_COUNT           63
#define A_PAGEABLE_MEM_ACCESS             65
#define A_PAGEABLE_USES_HOST_PAGE_TABLES  66
#define A_PCI_BUS_ID                      67
#define A_PCI_DEVICE_ID                   68
#define A_PCI_DOMAIN_ID                   69
#define A_PERSISTING_L2_MAX               70
#define A_REGS_PER_BLOCK                  71
#define A_REGS_PER_MP                     72
#define A_RESERVED_SHARED_MEM_PER_BLOCK   73
#define A_MAX_SHARED_MEM_PER_BLOCK        74
#define A_SHARED_MEM_PER_BLOCK_OPTIN      75
#define A_SHARED_MEM_PER_MP               76
#define A_STREAM_PRIORITIES               78
#define A_SURFACE_ALIGNMENT               79
#define A_TEXTURE_ALIGNMENT               81
#define A_TEXTURE_PITCH_ALIGNMENT         82
#define A_TOTAL_CONSTANT_MEM              83
#define A_TOTAL_GLOBAL_MEM                84
#define A_UNIFIED_ADDRESSING              85
#define A_WARP_SIZE                       87
#define A_MEMORY_POOLS                    88
#define A_HOST_REGISTER_SUPPORTED         90

static int fill(hipDeviceProp_t *p, int dev) {
    ensure();
    std::memset(p, 0, sizeof(hipDeviceProp_t));
    if (!g_drv) return 1; /* hipErrorInvalidValue */
    int v = 0;
    if (s_init) s_init(0);
    if (s_name) {
        char nb[256] = {0};
        if (s_name(nb, sizeof(nb), dev) == 0) std::snprintf(p->name, sizeof(p->name), "%s", nb);
    }
    if (s_attr) {
        if (s_attr(&v, A_CC_MAJOR, dev) == 0)                   p->major = v;
        if (s_attr(&v, A_CC_MINOR, dev) == 0)                   p->minor = v;
        if (s_attr(&v, A_MULTI_PROCESSOR_COUNT, dev) == 0)      p->multiProcessorCount = v;
        if (s_attr(&v, A_INTEGRATED, dev) == 0)                 p->integrated = v;
        if (s_attr(&v, A_WARP_SIZE, dev) == 0)                  p->warpSize = v;
        if (s_attr(&v, A_MAX_SHARED_MEM_PER_BLOCK, dev) == 0)   p->sharedMemPerBlock = (size_t)v;
        if (s_attr(&v, A_TOTAL_GLOBAL_MEM, dev) == 0)           p->totalGlobalMem = (size_t)v;
        if (s_attr(&v, A_CLOCK_RATE, dev) == 0)                 p->clockRate = v;
        if (s_attr(&v, A_MEMORY_CLOCK_RATE, dev) == 0)          p->memoryClockRate = v;
        if (s_attr(&v, A_MEMORY_BUS_WIDTH, dev) == 0)           p->memoryBusWidth = v;
        if (s_attr(&v, A_MAX_THREADS_PER_BLOCK, dev) == 0)      p->maxThreadsPerBlock = v;
        if (s_attr(&v, A_MAX_BLOCK_DIM_X, dev) == 0)            p->maxThreadsDim[0] = v;
        if (s_attr(&v, A_MAX_BLOCK_DIM_Y, dev) == 0)            p->maxThreadsDim[1] = v;
        if (s_attr(&v, A_MAX_BLOCK_DIM_Z, dev) == 0)            p->maxThreadsDim[2] = v;
        if (s_attr(&v, A_MAX_GRID_DIM_X, dev) == 0)             p->maxGridSize[0] = v;
        if (s_attr(&v, A_MAX_GRID_DIM_Y, dev) == 0)             p->maxGridSize[1] = v;
        if (s_attr(&v, A_MAX_GRID_DIM_Z, dev) == 0)             p->maxGridSize[2] = v;
        if (s_attr(&v, A_REGS_PER_BLOCK, dev) == 0)             p->regsPerBlock = v;
        if (s_attr(&v, A_REGS_PER_MP, dev) == 0)                p->regsPerMultiprocessor = v;
        if (s_attr(&v, A_L2_CACHE_SIZE, dev) == 0)              p->l2CacheSize = v;
        if (s_attr(&v, A_MAX_THREADS_PER_MP, dev) == 0)         p->maxThreadsPerMultiProcessor = v;
        if (s_attr(&v, A_CAN_MAP_HOST_MEMORY, dev) == 0)        p->canMapHostMemory = v;
        if (s_attr(&v, A_CONCURRENT_KERNELS, dev) == 0)         p->concurrentKernels = v;
        if (s_attr(&v, A_COMPUTE_MODE, dev) == 0)               p->computeMode = v;
        if (s_attr(&v, A_KERNEL_EXEC_TIMEOUT, dev) == 0)        p->kernelExecTimeoutEnabled = v;
        if (s_attr(&v, A_IS_MULTI_GPU_BOARD, dev) == 0)         p->isMultiGpuBoard = v;
        if (s_attr(&v, A_MULTI_GPU_BOARD_GROUP, dev) == 0)      p->multiGpuBoardGroupID = v;
        if (s_attr(&v, A_PCI_BUS_ID, dev) == 0)                 p->pciBusID = v;
        if (s_attr(&v, A_PCI_DEVICE_ID, dev) == 0)              p->pciDeviceID = v;
        if (s_attr(&v, A_PCI_DOMAIN_ID, dev) == 0)              p->pciDomainID = v;
        if (s_attr(&v, A_TOTAL_CONSTANT_MEM, dev) == 0)         p->totalConstMem = (size_t)v;
        if (s_attr(&v, A_LUID, dev) == 0)                       std::memcpy(p->luid, &v, 4);
        if (s_attr(&v, A_LUID_NODE_MASK, dev) == 0)             p->luidDeviceNodeMask = (unsigned)v;
        if (s_attr(&v, A_SHARED_MEM_PER_MP, dev) == 0)          p->sharedMemPerMultiprocessor = (size_t)v;
        if (s_attr(&v, A_SHARED_MEM_PER_BLOCK_OPTIN, dev) == 0) p->sharedMemPerBlockOptin = (size_t)v;
        if (s_attr(&v, A_RESERVED_SHARED_MEM_PER_BLOCK, dev) == 0) p->reservedSharedMemPerBlock = (size_t)v;
        if (s_attr(&v, A_PERSISTING_L2_MAX, dev) == 0)          p->persistingL2CacheMaxSize = v;
        if (s_attr(&v, A_MAX_BLOCKS_PER_MP, dev) == 0)          p->maxBlocksPerMultiProcessor = v;
        if (s_attr(&v, A_ACCESS_POLICY_MAX_WINDOW, dev) == 0)   p->accessPolicyMaxWindowSize = v;
        if (s_attr(&v, A_ASYNC_ENGINE_COUNT, dev) == 0)         p->asyncEngineCount = v;
        if (s_attr(&v, A_STREAM_PRIORITIES, dev) == 0)          p->streamPrioritiesSupported = v;
        if (s_attr(&v, A_SURFACE_ALIGNMENT, dev) == 0)          p->surfaceAlignment = (size_t)v;
        if (s_attr(&v, A_TEXTURE_ALIGNMENT, dev) == 0)          p->textureAlignment = (size_t)v;
        if (s_attr(&v, A_TEXTURE_PITCH_ALIGNMENT, dev) == 0)    p->texturePitchAlignment = (size_t)v;
        if (s_attr(&v, A_MAX_PITCH, dev) == 0)                  p->memPitch = (size_t)v;
        if (s_attr(&v, A_COOPERATIVE_LAUNCH, dev) == 0)         p->cooperativeLaunch = v;
        if (s_attr(&v, A_COOPERATIVE_MULTI_DEV, dev) == 0)      p->cooperativeMultiDeviceLaunch = v;
        if (s_attr(&v, A_DIRECT_MANAGED_FROM_HOST, dev) == 0)   p->directManagedMemAccessFromHost = v;
        if (s_attr(&v, A_CONCURRENT_MANAGED, dev) == 0)         p->concurrentManagedAccess = v;
        if (s_attr(&v, A_MANAGED_MEMORY, dev) == 0)             p->managedMemory = v;
        if (s_attr(&v, A_PAGEABLE_MEM_ACCESS, dev) == 0)        p->pageableMemoryAccess = v;
        if (s_attr(&v, A_PAGEABLE_USES_HOST_PAGE_TABLES, dev) == 0) p->pageableMemoryAccessUsesHostPageTables = v;
        if (s_attr(&v, A_HOST_NATIVE_ATOMIC, dev) == 0)         p->hostNativeAtomicSupported = v;
        if (s_attr(&v, A_ECC_ENABLED, dev) == 0)                p->ECCEnabled = v;
        if (s_attr(&v, A_COMPUTE_PREEMPTION, dev) == 0)         p->computePreemptionSupported = v;
        if (s_attr(&v, A_CAN_USE_HOST_PTR_REG_MEM, dev) == 0)   p->canUseHostPointerForRegisteredMem = v;
        if (s_attr(&v, A_UNIFIED_ADDRESSING, dev) == 0)         p->unifiedAddressing = v;
        if (s_attr(&v, A_MEMORY_POOLS, dev) == 0)               p->memoryPoolsSupported = v;
        if (s_attr(&v, A_HOST_REGISTER_SUPPORTED, dev) == 0)    p->hostRegisterSupported = v;
        if (s_attr(&v, A_GLOBAL_L1, dev) == 0)                  p->globalL1CacheSupported = v;
        if (s_attr(&v, A_LOCAL_L1, dev) == 0)                   p->localL1CacheSupported = v;
    }
    if (p->totalGlobalMem == 0 && s_meminfo) {
        size_t fr = 0, tot = 0;
        if (s_meminfo(&fr, &tot, dev) == 0) p->totalGlobalMem = tot;
    }
    /* gcnArchName: the old runtime writes its own (R0000) struct into buf; scan it for "gfx...". */
    if (s_props) {
        unsigned char buf[2048];
        std::memset(buf, 0, sizeof(buf));
        if (s_props((hipDeviceProp_t *)buf, dev) == 0) {
            for (size_t i = 0; i + 4 < sizeof(buf); i++) {
                if (buf[i] == 'g' && buf[i + 1] == 'f' && buf[i + 2] == 'x') {
                    size_t j = i + 3;
                    while (j < sizeof(buf) &&
                           ((buf[j] >= '0' && buf[j] <= '9') || buf[j] == ':' || buf[j] == '-' ||
                            buf[j] == '+' || (buf[j] >= 'a' && buf[j] <= 'z'))) j++;
                    size_t len = j - i;
                    if (len > 0 && len < sizeof(p->gcnArchName)) {
                        std::memcpy(p->gcnArchName, buf + i, len);
                        p->gcnArchName[len] = '\0';
                    }
                    break;
                }
            }
        }
    }
    return 0; /* hipSuccess */
}

extern "C" hipError_t hipGetDevicePropertiesR0600(hipDeviceProp_t *prop, int device) {
    return (hipError_t)fill(prop, device);
}

extern "C" hipError_t hipExtGetLastError(void) {
    ensure();
    return s_lasterr ? (hipError_t)s_lasterr() : (hipError_t)0;
}

// ---- fatbin rewrite: new-clang offload bundle -> raw ELF for the 5.7-era runtime ----
// The wheel clang (ROCm 10.2) emits __CLANG_OFFLOAD_BUNDLE__ fat binaries whose v2
// header the 5.7-era comgr cannot resolve, so the runtime builds an empty program and
// every kernel lookup fails ("Cannot find Symbol with name: ...", rc=303 at launch).
// Fix: at registration time extract the amdgcn code object's ELF from the bundle and
// hand the runtime a raw ELF image. The 5.7 runtime then takes its non-bundle path
// (hip_fatbin.cpp:104-116: raw ELF -> amd::Program) and never touches comgr bundling.
typedef struct { unsigned int magic; unsigned int version; void *binary; void *dummy1; }
    fatbin_wrapper_t;
typedef void* (*fn_regfat_t)(const void *);
static fn_regfat_t s_regfat = nullptr;
static const char BUNDLE_MAGIC[25] = "__CLANG_OFFLOAD_BUNDLE__"; // 24 chars + NUL

extern "C" void* __hipRegisterFatBinary(const void *image) {
    ensure();
    if (!s_regfat) s_regfat = (fn_regfat_t)GetProcAddress(g_drv, "__hipRegisterFatBinary");
    if (!image || !s_regfat) return nullptr;
    fatbin_wrapper_t *w = (fatbin_wrapper_t *)image;
    const unsigned char *blob = (const unsigned char *)w->binary;
    FILE *lg = fopen("C:\\Users\\Administrator\\AppData\\Local\\Temp\\shimlog.txt", "a");
    if (lg) {
        fprintf(lg, "regfat image=%p magic=0x%08x version=%u binary=%p\n",
                image, w->magic, w->version, w->binary);
        if (blob) {
            fprintf(lg, "blob[0..31]: ");
            for (int i = 0; i < 32; i++) fprintf(lg, "%02x ", blob[i]);
            fprintf(lg, "\n");
        }
    }
    if (!blob) { if (lg) fclose(lg); return s_regfat(image); }
    // Locate the bundle magic within the first 4 KB (tolerates any prefix header).
    long moff = -1;
    for (size_t i = 0; i + 24 <= 4096; i++) {
        if (std::memcmp(blob + i, BUNDLE_MAGIC, 24) == 0) { moff = (long)i; break; }
    }
    if (moff < 0) { if (lg) { fprintf(lg, "no bundle magic found\n"); fclose(lg); } return s_regfat(image); }
    const unsigned char *b = blob + moff;
    uint64_t count = 0;
    std::memcpy(&count, b + 24, 8);
    if (lg) fprintf(lg, "moff=%ld count=%llu\n", moff, (unsigned long long)count);
    // Entry layout (5.7 hip_code_object.cpp:52-57): {u64 offset, u64 size, u64 idSize, id[]}.
    size_t p = 32;
    uint64_t elfOff = 0, elfSz = 0;
    bool found = false;
    for (uint64_t e = 0; e < count && e < 16; e++) {
        uint64_t off = 0, sz = 0, idl = 0;
        std::memcpy(&off, b + p, 8);
        std::memcpy(&sz, b + p + 8, 8);
        std::memcpy(&idl, b + p + 16, 8);
        const char *id = (const char *)(b + p + 24);
        if (lg) fprintf(lg, "entry%llu off=%llu sz=%llu idl=%llu id=%.30s\n",
                        (unsigned long long)e, (unsigned long long)off,
                        (unsigned long long)sz, (unsigned long long)idl, id);
        // entry id looks like "hip-amdgcn-amd-amdhsa--gfx906"; find the amdgcn part.
        size_t n = idl < 40 ? (size_t)idl : 40;
        bool isAmd = false, is906 = false;
        for (size_t k = 0; k + 6 <= n; k++) {
            if (std::memcmp(id + k, "amdgcn", 6) == 0) {
                isAmd = true;
                if (k + 11 <= n && std::memcmp(id + k + 6, "cn-amd-am", 8) == 0) { /* amdgcn-amd */ }
                break;
            }
        }
        for (size_t k = 0; k + 6 <= n; k++)
            if (std::memcmp(id + k, "gfx906", 6) == 0) { is906 = true; break; }
        if (isAmd && sz > 0) {
            if (is906) { found = true; elfOff = off; elfSz = sz; break; }
            if (!found) { found = true; elfOff = off; elfSz = sz; }
        }
        p += 24 + (size_t)idl;
    }
    if (!found || elfOff + elfSz > 64ull * 1024 * 1024 ||
        std::memcmp(b + elfOff, "\x7f" "ELF", 4) != 0) {
        if (lg) {
            fprintf(lg, "no-elf: found=%d off=%llu sz=%llu magic4=%02x%02x%02x%02x\n",
                    (int)found, (unsigned long long)elfOff, (unsigned long long)elfSz,
                    found ? b[elfOff] : 0, found ? b[elfOff + 1] : 0,
                    found ? b[elfOff + 2] : 0, found ? b[elfOff + 3] : 0);
            fclose(lg);
        }
        return s_regfat(image); // unexpected layout: forward untouched
    }
    unsigned char *copy = (unsigned char *)std::malloc((size_t)elfSz);
    if (!copy) { if (lg) fclose(lg); return s_regfat(image); }
    std::memcpy(copy, b + elfOff, (size_t)elfSz);
    if (lg)
        fprintf(lg, "rewrite-ok elfOff=%llu elfSz=%llu copy=%p\n",
                (unsigned long long)elfOff, (unsigned long long)elfSz, (void *)copy);
    // The wrapper section (.hipFatBinSegment) is read-only (characteristics 0x40400040,
    // no IMAGE_SCN_MEM_WRITE), so never write through w->binary. Build a heap copy of
    // the wrapper that points at the extracted raw ELF; the runtime takes its
    // non-bundle path on the copy and never touches comgr bundling.
    fatbin_wrapper_t *cw = (fatbin_wrapper_t *)std::malloc(sizeof(fatbin_wrapper_t));
    if (!cw) { std::free(copy); if (lg) { fclose(lg); return s_regfat(image); } return s_regfat(image); }
    cw->magic = w->magic;
    cw->version = w->version;
    cw->binary = copy;
    cw->dummy1 = w->dummy1;
    if (lg) { fprintf(lg, "wrapper-copy=%p -> binary=%p\n", (void *)cw, copy); fclose(lg); }
    return s_regfat(cw);
}

// ---- HIP 6+ APIs the driver runtime (HIP 5.7 era) does not export ----
// Needed by wheel consumers: hipDrvLaunchKernelEx <- libtensilelite-host.dll,
// hipLink{Create,AddData,Complete,Destroy} <- rocfft.dll.

typedef int (*fn_ext_launch_t)(const void *, dim3, dim3, void **, size_t,
                               hipStream_t, hipEvent_t, hipEvent_t, int);
static fn_ext_launch_t s_extlaunch = nullptr;

extern "C" hipError_t hipDrvLaunchKernelEx(const HIP_LAUNCH_CONFIG *config,
                                           hipFunction_t f, void **params,
                                           void **extra) {
    ensure();
    if (!s_extlaunch)
        s_extlaunch = (fn_ext_launch_t)GetProcAddress(g_drv, "hipExtLaunchKernel");
    if (!config || !s_extlaunch) return (hipError_t)1; /* hipErrorInvalidValue */
    (void)extra;
    dim3 nb(config->gridDimX, config->gridDimY, config->gridDimZ);
    dim3 bd(config->blockDimX, config->blockDimY, config->blockDimZ);
    return (hipError_t)s_extlaunch((const void *)f, nb, bd, params,
                                   (size_t)config->sharedMemBytes, config->hStream,
                                   nullptr, nullptr, 0);
}

// Single-input JIT link approximation: keep the last added blob and hand it
// back as the "linked" image. Enough for rocfft's single-bitcode link path.
struct LinkStateImpl { void *data; size_t size; };

extern "C" hipError_t hipLinkCreate(unsigned int numOptions, hipJitOption *options,
                                    void **optionValues, hipLinkState_t *stateOut) {
    (void)numOptions; (void)options; (void)optionValues;
    if (!stateOut) return (hipError_t)1;
    *stateOut = (hipLinkState_t)new LinkStateImpl{nullptr, 0};
    return (hipError_t)0;
}

extern "C" hipError_t hipLinkAddData(hipLinkState_t state, hipJitInputType type,
                                     void *data, size_t size, const char *name,
                                     unsigned int numOptions, hipJitOption *options,
                                     void **optionValues) {
    (void)type; (void)name; (void)numOptions; (void)options; (void)optionValues;
    if (!state || !data) return (hipError_t)1;
    LinkStateImpl *s = (LinkStateImpl *)state;
    s->data = data;
    s->size = size;
    return (hipError_t)0;
}

extern "C" hipError_t hipLinkComplete(hipLinkState_t state, void **hipBinOut,
                                      size_t *sizeOut) {
    LinkStateImpl *s = (LinkStateImpl *)state;
    if (!state || !s->data) return (hipError_t)1;
    if (hipBinOut) *hipBinOut = s->data;
    if (sizeOut) *sizeOut = s->size;
    return (hipError_t)0;
}

extern "C" hipError_t hipLinkDestroy(hipLinkState_t state) {
    delete (LinkStateImpl *)state;
    return (hipError_t)0;
}