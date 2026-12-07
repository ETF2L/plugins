/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The integer arithmetic SourceMod has no function for.
 */

#if defined _etf2l_common_math_included
#endinput
#endif
#define _etf2l_common_math_included

/**
 * The smaller of two numbers.
 */
stock int Math_Min(int a, int b) {
	return a < b ? a : b;
}

/**
 * The larger of two numbers.
 */
stock int Math_Max(int a, int b) {
	return a > b ? a : b;
}

/**
 * A number without its sign.
 */
stock int Math_Abs(int value) {
	return value < 0 ? -value : value;
}
