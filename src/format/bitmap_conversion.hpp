#pragma once

#include "../../include/bitmap.hpp"
#include "../bitmap/bitmap.h"

namespace BmpTool {
namespace Detail {

Result<Bitmap, BitmapError> fromBitmapFile(const ::Bitmap::File& file);
Result<::Bitmap::File, BitmapError> toBitmapFile(const Bitmap& bitmap);

} // namespace Detail
} // namespace BmpTool

