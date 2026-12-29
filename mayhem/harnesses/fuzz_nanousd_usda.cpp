// nanousd USDA (text) layer parser.
#include "nanousd/usda_parser.h"
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    nanousd::ParseUsda(std::string_view(reinterpret_cast<const char *>(data), size));
    return 0;
}
