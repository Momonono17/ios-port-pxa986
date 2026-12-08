/*
 * GoyaGPUSpoof: publishes an IOAccelerator that looks like the iPad2,1 PowerVR
 * SGX543MP2 to iOS 9 userland, and forwards to a replaceable backend.
 * SKELETON: never compiled against xnu-hd2, never run. See README.md.
 */
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOLib.h>
#include <pexpert/pexpert.h>

enum { GOYA_GPU_NULL = 0, GOYA_GPU_CPU = 1, GOYA_GPU_VIVANTE = 2 };

struct GoyaGPUBackend {                 /* swap this table to change the real GPU */
    const char *name;
    int  (*open)(void);
    int  (*submit)(const void *cmds, uint32_t len);   /* PowerVR-format stream */
    int  (*present)(uint32_t surface_id);             /* show a surface */
};

static int null_open(void)                        { return 0; }
static int null_submit(const void *c, uint32_t n) { (void)c; (void)n; return 0; }
static int null_present(uint32_t s)               { (void)s; return 0; }
static const GoyaGPUBackend gBackends[] = {
    { "null", null_open, null_submit, null_present },
    /* { "cpu", ... }, { "vivante", ... }  -- to write */
};

class GoyaGPUSpoof : public IOService {
    OSDeclareDefaultStructors(GoyaGPUSpoof)
public:
    const GoyaGPUBackend *backend;
    virtual bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
    virtual IOReturn newUserClient(task_t, void *, UInt32, IOUserClient **) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(GoyaGPUSpoof, IOService)

bool GoyaGPUSpoof::start(IOService *provider)
{
    uint32_t sel = GOYA_GPU_NULL;
    if (!IOService::start(provider)) return false;
    PE_parse_boot_argn("goya_gpu", &sel, sizeof(sel));
    if (sel >= sizeof(gBackends) / sizeof(gBackends[0])) sel = GOYA_GPU_NULL;
    backend = &gBackends[sel];
    backend->open();
    /* identity iOS userland looks for */
    setProperty("IOClass", "IMGSGX543");
    setProperty("IOProviderClass", "IOPlatformDevice");
    setProperty("model", "SGX543MP2");
    setProperty("IOGoyaBackend", backend->name);
    /* iOS 9 reads this to build /System/Library/Extensions/%s.bundle/%s (verified in dyld cache). */
    setProperty("IOGLESBundleName", "GoyaSW");
    registerService();
    return true;
}

IOReturn GoyaGPUSpoof::newUserClient(task_t, void *, UInt32, IOUserClient **)
{
    return kIOReturnUnsupported;   /* TODO: IOUserClient that calls backend->submit/present */
}
