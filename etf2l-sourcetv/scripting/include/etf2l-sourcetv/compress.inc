/**
 * Copyright 2026 ETF2L Contributors, davenonymous
 *
 * The compression of a demo to <demo>.<suffix> after its upload, in the
 * background with the smarchive extension, which is optional, in the format
 * of sm_etf2l_sourcetv_compress_format (names.inc's DemoCodec). Once
 * written, the .dem is deleted unless sm_etf2l_sourcetv_compress_keep is on,
 * and its upload state moves to the compressed demo (is copied while the
 * .dem stays). The upload attempt (uploads.inc) decompresses a compressed
 * demo of any format by its suffix, with the availability and codec helpers
 * here.
 */

#if defined _etf2l_sourcetv_compress_included
#endinput
#endif
#define _etf2l_sourcetv_compress_included

bool g_NotedCompressionUnavailable = false;

static bool IsCompressionAvailable() {
	return ETF2L_IsPluginNativeAvailable("Compression.CompressFile");
}

/**
 * Whether smarchive can decompress a demo.
 */
bool Compress_IsDecompressionAvailable() {
	return ETF2L_IsPluginNativeAvailable("Compression.DecompressFile");
}

// Puts back the previous value of an unknown format.
public void OnCompressFormatChanged(ConVar cvar, const char[] oldValue, const char[] newValue) {
	if (DemoCodecByName(newValue) != DemoCodec_None) {
		return;
	}
	char names[64];
	ListDemoCodecNames(names, sizeof(names));
	char shownNewValue[SHOWN_PATH_LENGTH];
	ETF2L_Escape(newValue, shownNewValue, sizeof(shownNewValue));
	char shownOldValue[SHOWN_PATH_LENGTH];
	ETF2L_Escape(oldValue, shownOldValue, sizeof(shownOldValue));
	ETF2L_LogWarning("sm_etf2l_sourcetv_compress_format \"%s\" is no format (%s), keeping \"%s\"", shownNewValue,
	                 names, shownOldValue);
	cvar.SetString(oldValue);
}

/**
 * The configured format; the change hook and the plugin's start keep it a
 * known one.
 */
static DemoCodec ConfiguredDemoCodec() {
	char name[16];
	g_CvarCompressFormat.GetString(name, sizeof(name));
	return DemoCodecByName(name);
}

/**
 * smarchive's format of a demo codec.
 */
CodecFormat Compress_ToCodecFormat(DemoCodec codec) {
	switch (codec) {
		case DemoCodec_Bzip2: {
			return CodecFormat_Bzip2;
		}
		case DemoCodec_Gzip: {
			return CodecFormat_Gzip;
		}
		case DemoCodec_Xz: {
			return CodecFormat_Xz;
		}
		case DemoCodec_Zstd: {
			return CodecFormat_Zstd;
		}
		case DemoCodec_Lz4: {
			return CodecFormat_Lz4;
		}
		case DemoCodec_Brotli: {
			return CodecFormat_Brotli;
		}
	}
	ThrowError("No codec format for demo codec %d", codec);
	return CodecFormat_Auto;
}

/**
 * The codec's options at the level, clamped into its range; the caller
 * deletes them.
 */
static CodecOptions NewCodecOptions(DemoCodec codec, int level) {
	int clamped = ClampDemoCodecLevel(codec, level);
	switch (codec) {
		case DemoCodec_Bzip2: {
			Bzip2Options options = new Bzip2Options();
			options.Level = clamped;
			return options;
		}
		case DemoCodec_Gzip: {
			GzipOptions options = new GzipOptions();
			options.Level = clamped;
			return options;
		}
		case DemoCodec_Xz: {
			XzOptions options = new XzOptions();
			options.Preset = clamped;
			return options;
		}
		case DemoCodec_Zstd: {
			ZstdOptions options = new ZstdOptions();
			options.Level = clamped;
			return options;
		}
		case DemoCodec_Lz4: {
			Lz4Options options = new Lz4Options();
			options.Level = clamped;
			return options;
		}
		case DemoCodec_Brotli: {
			BrotliOptions options = new BrotliOptions();
			options.Quality = clamped;
			return options;
		}
	}
	ThrowError("No codec options for demo codec %d", codec);
	return null;
}

/**
 * Says once in the server console that demos stay uncompressed.
 */
void Compress_NoteIfUnavailable() {
	if (g_NotedCompressionUnavailable || !g_CvarCompress.BoolValue || IsCompressionAvailable()) {
		return;
	}
	g_NotedCompressionUnavailable = true;
	ETF2L_PrintToServer("{warning}%t", "Compression unavailable");
}

/**
 * Compresses an uploaded demo in the configured format, when compression
 * is on and available.
 */
void Compress_AfterUpload(const char[] demo) {
	if (IsCompressedDemo(demo) || !g_CvarCompress.BoolValue || !IsCompressionAvailable()) {
		return;
	}
	if (!IsPathForSmarchive(demo)) {
		FailCompression(demo, SMARCHIVE_PATH_REFUSAL);
		return;
	}

	DemoCodec codec = ConfiguredDemoCodec();
	char compressed[PLATFORM_MAX_PATH];
	FormatEx(compressed, sizeof(compressed), "%s.%s", demo, DEMO_CODEC_SUFFIXES[codec]);
	DataPack pack = new DataPack();
	pack.WriteString(demo);
	pack.WriteString(compressed);
	CodecOptions options = NewCodecOptions(codec, g_CvarCompressLevel.IntValue);
	Compression.CompressFile(demo, compressed, options, OnDemoCompressed, pack, true, false);
	delete options;
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	ETF2L_LogInfo("Compressing %s with %s", shownDemo, DEMO_CODEC_NAMES[codec]);
}

public void OnDemoCompressed(ArchiveError error, ArchiveResult result, any data) {
	DataPack pack = view_as<DataPack>(data);
	pack.Reset();
	char demo[PLATFORM_MAX_PATH];
	pack.ReadString(demo, sizeof(demo));
	char compressed[PLATFORM_MAX_PATH];
	pack.ReadString(compressed, sizeof(compressed));
	delete pack;

	if (error != ArchiveError_None) {
		char message[256];
		result.GetMessage(message, sizeof(message));
		FailCompression(demo, message);
		return;
	}

	// A .dem left behind keeps its upload state, so it is not uploaded again.
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	bool keepDemo = g_CvarCompressKeep.BoolValue;
	bool isDemoDeleted = !keepDemo && DeleteFile(demo);
	if (!keepDemo && !isDemoDeleted) {
		ETF2L_LogError("Could not delete %s after compressing it", shownDemo);
	}
	UploadState_Copy(demo, compressed, isDemoDeleted);

	char size[32];
	FormatFileSize(FileSize(compressed), size, sizeof(size));
	char shownCompressed[SHOWN_PATH_LENGTH];
	ETF2L_Escape(compressed, shownCompressed, sizeof(shownCompressed));
	ETF2L_LogInfo("Compressed %s to %s (%s)", shownDemo, shownCompressed, size);
	Messages_PrintPhraseToAdmins("{admin}%t", "Compressed", shownCompressed, size);
}

static void FailCompression(const char[] demo, const char[] problem) {
	char shownDemo[SHOWN_PATH_LENGTH];
	ETF2L_Escape(demo, shownDemo, sizeof(shownDemo));
	char shownProblem[SHOWN_PATH_LENGTH];
	ETF2L_Escape(problem, shownProblem, sizeof(shownProblem));
	ETF2L_LogError("Compression of %s failed: %s", shownDemo, shownProblem);
	Messages_PrintToAdmins("{error}", "Compression failed");
	Messages_PrintDetailsToAdmins("Compression of %s failed: %s", shownDemo, shownProblem);
}
