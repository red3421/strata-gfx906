// comgr_shim.cpp — custom amd_comgr.dll forwarding layer for the gfx906/MI50 build.
//
// The driver's own amd_comgr.dll (ROCm 5.7 generation) fails to extract the ISA
// name from code objects produced by the ROCm 10.2 clang (amd_comgr_get_data_isa_name
// returns ERROR_OUT_OF_RESOURCES), which makes clr's Program::createKernelMetadataMap
// bail out ("COMGR failed to get code object ISA name") and no kernel gets registered.
//
// This DLL is the amd_comgr.dll the driver runtime loads. Every symbol is re-exported
// and forwarded to the driver's real comgr (amd_comgr_drv.dll) via an import library,
// EXCEPT amd_comgr_get_data_isa_name, which is implemented here: the engine's code
// objects are all compiled for gfx906, so the ISA name is returned directly.
//
// Build: link /DLL /OUT:amd_comgr.dll comgr_shim.obj amd_comgr_drv.lib @exports.rsp

#include <stddef.h>

typedef void*            amd_comgr_data_t;
typedef int              amd_comgr_status_t;
#define AMD_COMGR_STATUS_SUCCESS 0

// Exact string the ROCm 10.2 comgr returns for a gfx906 code object
// (verified with the comgrprobe: need=26 -> "amdgcn-amd-amdhsa--gfx906\0").
static const char kIsaName[] = "amdgcn-amd-amdhsa--gfx906";

extern "C" amd_comgr_status_t __cdecl amd_comgr_get_data_isa_name(
    amd_comgr_data_t data,
    size_t*          size,
    char*            isa_name)
{
    (void)data;
    const size_t need = sizeof(kIsaName); // 26: 25 chars + NUL
    if (size != NULL) {
        *size = need;
    }
    if (isa_name != NULL) {
        for (size_t i = 0; i < need; ++i) {
            isa_name[i] = kIsaName[i];
        }
    }
    return AMD_COMGR_STATUS_SUCCESS;
}