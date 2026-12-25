#pragma once
// Include it first in every test that compares fights bit by bit. It switches off fast-math and fused multiply-add for the
// whole file, as Private/CombatShared.h does for the rules.
#if defined(__clang__)
#pragma float_control(precise, on)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma float_control(precise, on)
#pragma fp_contract(off)
#endif
