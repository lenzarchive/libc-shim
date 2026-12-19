#pragma once
#include_next <dirent.h>
#undef DT_REG
#define DT_REG 0
#define d_type d_ino
