// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <chiaki/session.h>
#include <stdio.h>
#include <string.h>

// One byte per access unit, with current sources first on the wire.
typedef struct {
	uint16_t frame;
	uint8_t sources;
	const char *wire;
} Packet;

typedef struct {
	const char *name;
	uint16_t previous;
	bool haptics;
	Packet packets[4];
	const char *expected;
} Case;

typedef struct {
	char frames[32];
	size_t count;
	bool invalid;
} Capture;

static void capture_frame(uint8_t *data, size_t size, void *user)
{
	Capture *capture = user;
	if(size != 1 || capture->count >= sizeof(capture->frames) - 1)
		capture->invalid = true;
	else
		capture->frames[capture->count++] = (char)*data;
}

static bool run_case(const Case *test)
{
	ChiakiSession session = { 0 };
	ChiakiAudioReceiver receiver;
	Capture audio = { 0 }, haptics = { 0 };
	session.audio_sink = (ChiakiAudioSink){ .frame_cb = capture_frame, .user = &audio };
	session.haptics_sink = (ChiakiAudioSink){ .frame_cb = capture_frame, .user = &haptics };
	if(chiaki_audio_receiver_init(&receiver, &session, NULL) != CHIAKI_ERR_SUCCESS)
		return false;
	receiver.frame_index_prev = test->previous;
	size_t expected_received = 0;
	for(size_t i = 0; i < sizeof(test->packets) / sizeof(test->packets[0]); ++i)
	{
		const Packet *source = &test->packets[i];
		if(!source->wire)
			break;
		size_t count = strlen(source->wire);
		if(!test->haptics) expected_received += count;
		uint8_t redundant = (uint8_t)(count - source->sources);
		ChiakiTakionAVPacket packet = {
			.codec = 5, .is_haptics = test->haptics, .frame_index = source->frame,
			.units_in_frame_total = count,
			.units_in_frame_fec = (1 << 8) | (redundant << 4) | source->sources,
			.data = (uint8_t *)source->wire, .data_size = count
		};
		chiaki_audio_receiver_av_packet(&receiver, &packet);
	}
	chiaki_audio_receiver_fini(&receiver);
	const char *expected_audio = test->haptics ? "" : test->expected;
	const char *expected_haptics = test->haptics ? test->expected : "";
	return session.stream_connection.audio_bytes_received == expected_received &&
		session.stream_connection.audio_bytes_delivered == strlen(expected_audio) &&
		!audio.invalid && !haptics.invalid &&
		strcmp(audio.frames, expected_audio) == 0 && strcmp(haptics.frames, expected_haptics) == 0;
}

int main(void)
{
	const Case cases[] = {
		{ "no loss", 0, false, {{1, 1, "A"}, {2, 1, "Ba"}}, "AB" },
		{ "single missing frame", 0, false, {{1, 1, "A"}, {3, 1, "CB"}}, "ABC" },
		{ "burst and multiple sources", 0, false, {{1, 1, "A"}, {4, 2, "DEBC"}}, "ABCDE" },
		{ "late and duplicate packets", 0, false, {{1, 2, "AB"}, {1, 2, "ab"}, {3, 1, "Cb"}, {2, 1, "b"}}, "ABC" },
		{ "startup padding", 0, false, {{2, 1, "BxxA"}}, "AB" },
		{ "sequence wrap", 65532, false, {{65533, 1, "A"}, {0, 1, "DBC"}}, "ABCD" },
		{ "sources only", 0, false, {{1, 3, "ABC"}, {4, 2, "DE"}}, "ABCDE" },
		{ "haptics retains source order", 0, true, {{1, 1, "A"}, {3, 1, "CB"}}, "AC" },
	};
	unsigned failures = 0;
	for(size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		bool pass = run_case(&cases[i]);
		printf("%s %s\n", pass ? "PASS" : "FAIL", cases[i].name);
		if(!pass)
			++failures;
	}
	return failures ? 1 : 0;
}
