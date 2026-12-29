#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang fp contract(off)
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4456 4458 4459)
#pragma float_control(precise, on, push)
#endif

#include "Presentation.cpp"
#include "Hud.cpp"

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma float_control(pop)
#pragma warning(pop)
#endif
