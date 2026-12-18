/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Numbers in files and on command lines: plain decimal numbers separated by
 * spaces, read without nan, inf or hex, and written with at most two
 * decimals and without trailing zeros, so hand edited files stay readable.
 */

#if defined _etf2l_branding_numbers_included
#endinput
#endif
#define _etf2l_branding_numbers_included

// The engine's coordinate range; an origin outside it is clamped by the engine.
#define COORD_LIMIT 16384.0
// The longest text of numbers read; a longer one is refused.
#define NUMBERS_INPUT_LENGTH 256
// Larger than any float but infinity, for telling finite numbers.
#define NUMBERS_FINITE_LIMIT 3.4e38
// Room for one written number, such as "-16384.25".
#define NUMBER_LENGTH 16
// Room for three written numbers and the spaces between them.
#define VECTOR_TEXT_LENGTH 64

/**
 * Reads whitespace separated plain decimal numbers. Only digits, sign and
 * point are accepted, so nan, inf and hex never get in, and a number too
 * long to be finite is refused.
 *
 * @return           How many were read, or -1 when a word is no number or
 *                   there are more than maxCount.
 */
int Numbers_Parse(const char[] input, float[] numbers, int maxCount) {
	char buffer[NUMBERS_INPUT_LENGTH];
	if (strcopy(buffer, sizeof(buffer), input) < strlen(input)) {
		return -1;
	}
	TrimString(buffer);

	int count = 0;
	int position = 0;
	// As long as the input, so that no word is cut short.
	char word[NUMBERS_INPUT_LENGTH];
	while (buffer[position] != '\0') {
		int next = BreakString(buffer[position], word, sizeof(word));
		if (count == maxCount) {
			return -1;
		}
		float value;
		if (!IsPlainDecimal(word) || StringToFloatEx(word, value) != strlen(word) || !Numbers_IsFinite(value)) {
			return -1;
		}
		numbers[count++] = value;
		if (next == -1) {
			break;
		}
		position += next;
	}
	return count;
}

/**
 * Whether a number is finite: not nan, not infinite.
 */
bool Numbers_IsFinite(float value) {
	return value == value && FloatAbs(value) <= NUMBERS_FINITE_LIMIT;
}

static bool IsPlainDecimal(const char[] word) {
	if (word[0] == '\0') {
		return false;
	}
	for (int position = 0; word[position] != '\0'; position++) {
		char character = word[position];
		if (!IsCharNumeric(character) && character != '-' && character != '+' && character != '.') {
			return false;
		}
	}
	return true;
}

/**
 * Reads exactly three numbers.
 */
bool Numbers_ParseVector(const char[] input, float vector[3]) {
	float numbers[3];
	if (Numbers_Parse(input, numbers, sizeof(numbers)) != 3) {
		return false;
	}
	vector = numbers;
	return true;
}

/**
 * A number rounded to two decimals, without trailing zeros: "50", "1.5",
 * "-0.25". SourceMod's "%.2f" cuts digits off instead of rounding, which
 * would write 15.9999 as 15.99, so the hundredths are counted in whole
 * numbers.
 */
void Numbers_Format(float value, char[] buffer, int maxlength) {
	int hundredths = RoundToFloor(FloatAbs(value) * 100.0 + 0.5);
	char sign[2];
	if (value < 0.0 && hundredths != 0) {
		sign = "-";
	}
	int fraction = hundredths % 100;
	if (fraction == 0) {
		FormatEx(buffer, maxlength, "%s%d", sign, hundredths / 100);
	} else if (fraction % 10 == 0) {
		FormatEx(buffer, maxlength, "%s%d.%d", sign, hundredths / 100, fraction / 10);
	} else {
		FormatEx(buffer, maxlength, "%s%d.%02d", sign, hundredths / 100, fraction);
	}
}

/**
 * A number rounded to the two decimals Numbers_Format writes, so that what
 * is kept is what a file read back gives.
 */
float Numbers_Round(float value) {
	float hundredths = float(RoundToFloor(FloatAbs(value) * 100.0 + 0.5));
	return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
}

/**
 * Three numbers as Numbers_Format writes them, separated by spaces.
 */
void Numbers_FormatVector(const float vector[3], char[] buffer, int maxlength) {
	char x[NUMBER_LENGTH];
	Numbers_Format(vector[0], x, sizeof(x));
	char y[NUMBER_LENGTH];
	Numbers_Format(vector[1], y, sizeof(y));
	char z[NUMBER_LENGTH];
	Numbers_Format(vector[2], z, sizeof(z));
	FormatEx(buffer, maxlength, "%s %s %s", x, y, z);
}

/**
 * Whether every coordinate lies inside the engine's range.
 */
bool Numbers_IsInsideWorld(const float origin[3]) {
	for (int axis = 0; axis < 3; axis++) {
		if (!Numbers_IsFinite(origin[axis]) || FloatAbs(origin[axis]) > COORD_LIMIT) {
			return false;
		}
	}
	return true;
}
