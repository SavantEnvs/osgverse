// KTX1/KTX2 texture container reader, plus the Basis Universal transcoder for KTX2 BasisLZ/UASTC payloads.
#include "ktx.h"

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    ktxTexture *tex = nullptr;
    if (ktxTexture_CreateFromMemory(data, size, KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT, &tex) != KTX_SUCCESS)
        return 0;
    if (tex->classId == ktxTexture2_c && ktxTexture2_NeedsTranscoding((ktxTexture2 *)tex))
        ktxTexture2_TranscodeBasis((ktxTexture2 *)tex, KTX_TTF_RGBA32, 0);
    ktxTexture_Destroy(tex);
    return 0;
}
