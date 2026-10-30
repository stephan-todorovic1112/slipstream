#pragma once
#include "msg_traits.hpp"

template <typename T>
requires IsValidBody<T>
struct MsgBody {
    T Body;
};