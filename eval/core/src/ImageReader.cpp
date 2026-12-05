#include "eval/ImageReader.h"

#include "eval/BmpReader.h"
#include "eval/PgmReader.h"
#include "eval/RawReader.h"
#include "eval/TiffReader.h"

namespace fpe {

std::unique_ptr<ImageReader> ImageReader::create(const std::string& extension, int rawWidth, int rawHeight) {
    if (extension == ".tif" || extension == ".tiff") return std::make_unique<TiffReader>();
    if (extension == ".bmp") return std::make_unique<BmpReader>();
    if (extension == ".pgm") return std::make_unique<PgmReader>();
    if (extension == ".raw") return std::make_unique<RawReader>(rawWidth, rawHeight);
    return nullptr;
}

}  // namespace fpe
