// FBX binary/ASCII parser (bundled ufbx).
#include "ufbx.h"
#include <stdint.h>
#include <stddef.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    ufbx_load_opts opts = { 0 };
    ufbx_error error;
    ufbx_scene *scene = ufbx_load_memory(data, size, &opts, &error);
    if (scene) ufbx_free_scene(scene);
    return 0;
}
