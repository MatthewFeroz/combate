#include "Deform.hpp"
#include <iterator>

namespace fl {
namespace {
#include "support_mesh.h"
}

SupportSurface supportSurface(int id) {
    return id ? SupportSurface{surface1, std::size(surface1)} : SupportSurface{surface0, std::size(surface0)};
}
}
