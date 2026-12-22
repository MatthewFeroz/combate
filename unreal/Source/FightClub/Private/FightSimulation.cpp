#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang fp contract(off)
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4456 4458 4459)
#pragma float_control(precise, on, push)
#endif

#include "Body.cpp"
#include "MoveData.cpp"
#include "InputBuffer.cpp"
#include "Contact.cpp"
#include "Deform.cpp"
#include "Fall.cpp"
#include "Fight.cpp"
#include "Footwork.cpp"
#include "Game.cpp"
#include "Impact.cpp"
#include "Motion.cpp"
#include "Pose.cpp"
#include "SupportMesh.cpp"

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma float_control(pop)
#pragma warning(pop)
#endif
