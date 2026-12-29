// stb_image decoder (PNG/JPG/BMP/TGA/GIF/HDR/PSD/PIC/PNM), the image reader used by osgVerse and tinygltf.
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    int w, h, c;
    if (size > 0x7fffffff) return -1;   /* stb_image takes an int length */
    stbi_info_from_memory(data, (int)size, &w, &h, &c);
    unsigned char *img = stbi_load_from_memory(data, (int)size, &w, &h, &c, 0);
    if (img) stbi_image_free(img);
    return 0;
}
