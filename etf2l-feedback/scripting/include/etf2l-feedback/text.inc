/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * Lines of text: the report and its sections are ArrayLists of lines, which
 * these stocks fill from formats, console output and the end of a file.
 */

#if defined _etf2l_feedback_text_included
#endinput
#endif
#define _etf2l_feedback_text_included

#define TEXT_LINE_LENGTH 1024
// What ServerCommandEx captures of a command's console output.
#define TEXT_OUTPUT_LENGTH 32768

// An empty list of lines; the caller deletes it.
stock ArrayList Text_NewLines() {
	return new ArrayList(ByteCountToCells(TEXT_LINE_LENGTH));
}

// Adds a formatted line.
stock void Text_Add(ArrayList lines, const char[] format, any ...) {
	char line[TEXT_LINE_LENGTH];
	VFormat(line, sizeof(line), format, 3);
	lines.PushString(line);
}

// Adds every line of a text, without a last empty one.
stock void Text_AddLinesOf(ArrayList lines, const char[] text) {
	int start = 0;
	while (text[start] != '\0') {
		char line[TEXT_LINE_LENGTH];
		int length = SplitString(text[start], "\n", line, sizeof(line));
		if (length == -1) {
			strcopy(line, sizeof(line), text[start]);
			lines.PushString(line);
			return;
		}
		lines.PushString(line);
		start += length;
	}
}

// The console output of a server command, as lines.
stock ArrayList Text_CommandOutput(const char[] command) {
	char output[TEXT_OUTPUT_LENGTH];
	ServerCommandEx(output, sizeof(output), "%s", command);
	ArrayList lines = Text_NewLines();
	Text_AddLinesOf(lines, output);
	return lines;
}

// The last count lines of a file, without their line breaks; null when the
// file cannot be read.
stock ArrayList Text_TailOfFile(const char[] path, int count) {
	File file = OpenFile(path, "r");
	if (file == null) {
		return null;
	}
	ArrayList lines = Text_NewLines();
	char line[TEXT_LINE_LENGTH];
	while (file.ReadLine(line, sizeof(line))) {
		TrimLineBreak(line);
		lines.PushString(line);
		if (lines.Length > count) {
			lines.Erase(0);
		}
	}
	delete file;
	return lines;
}

static void TrimLineBreak(char[] line) {
	int length = strlen(line);
	while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
		line[--length] = '\0';
	}
}

// Adds a section: a heading and its lines as a fenced block, "(none)" for no
// lines. Takes the lines over.
stock void Text_AddSection(ArrayList report, const char[] heading, ArrayList body) {
	Text_Add(report, "## %s", heading);
	report.PushString("");
	report.PushString("```text");
	if (body.Length == 0) {
		report.PushString("(none)");
	}
	for (int i = 0; i < body.Length; i++) {
		char line[TEXT_LINE_LENGTH];
		body.GetString(i, line, sizeof(line));
		report.PushString(line);
	}
	report.PushString("```");
	report.PushString("");
	delete body;
}
