// msscript: force-included before every source file. What Classic's Visual C++ project set for every file.
#pragma once
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX_OFF
#define _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH

// msscript: Classic's test-bench hooks (tools/compat-msc/prelude.h), here with no bench
#define MSRBENCH_INIT()
#define MSRBENCH_FRAME()
#define MSRBENCH_BLOW_BEGIN
#define MSRBENCH_BLOW_RAW
#define MSRBENCH_BLOW_END(target, roll, dodged)
#define MSRBENCH_TOOK(givehp) givehp
#define MSRBENCH_BOT_IS_NO_PLAYER true
