// BC1 to BC5 blocks to texels, for GPUs without them. After the Khronos Data Format
// Specification, "S3TC compressed texture formats" (BC1, BC2, BC3) and "RGTC compressed texture
// formats" (BC4, BC5).
#pragma once
#include <cstdint>

namespace bc {
// kind: 1 BC1, 2 BC2, 3 BC3, 4 BC4, 5 BC5. Rows of the 4x4 block, texel 0 at the top left.
// BC4 and BC5 write the signed bytes of a SNORM format when snorm is set.
void decode(int kind, bool snorm, const uint8_t* block, uint8_t out[16][4]);
}
