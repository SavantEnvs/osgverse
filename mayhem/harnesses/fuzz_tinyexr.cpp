// OpenEXR decoder (bundled tinyexr, with miniz/piz).
#define TINYEXR_IMPLEMENTATION
#include "tinyexr.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    float *rgba = nullptr; int w = 0, h = 0; const char *err = nullptr;
    if (LoadEXRFromMemory(&rgba, &w, &h, data, size, &err) == TINYEXR_SUCCESS) free(rgba);
    else if (err) FreeEXRErrorMessage(err);

    EXRVersion version;
    if (ParseEXRVersionFromMemory(&version, data, size) == TINYEXR_SUCCESS && version.multipart) {
        EXRHeader **headers = nullptr; int num = 0; err = nullptr;
        if (ParseEXRMultipartHeaderFromMemory(&headers, &num, &version, data, size, &err) == TINYEXR_SUCCESS) {
            std::vector<EXRImage> images(num);
            for (int i = 0; i < num; i++) InitEXRImage(&images[i]);
            if (LoadEXRMultipartImageFromMemory(images.data(), (const EXRHeader **)headers, num, data, size, &err) == TINYEXR_SUCCESS)
                for (int i = 0; i < num; i++) FreeEXRImage(&images[i]);
            else if (err) FreeEXRErrorMessage(err);
            for (int i = 0; i < num; i++) { FreeEXRHeader(headers[i]); free(headers[i]); }
            free(headers);
        } else if (err) FreeEXRErrorMessage(err);
    }
    return 0;
}
