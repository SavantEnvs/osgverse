// nanousd USDC (binary crate) layer parser.
#include "nanousd/usdc_parser.h"

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    nanousd::ParseUsdc(data, size);
    return 0;
}
