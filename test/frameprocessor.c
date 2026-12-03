// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <munit.h>
#include <chiaki/frameprocessor.h>
#include <chiaki/fec.h>
#include "test_log.h"
#include <string.h>

static ChiakiTakionAVPacket packet(unsigned index, uint8_t *data, size_t size)
{
    ChiakiTakionAVPacket p = {0};
    p.is_video = true;
    p.unit_index = index;
    p.units_in_frame_total = 3;
    p.units_in_frame_fec = 1;
    p.data = data;
    p.data_size = size;
    return p;
}

// A high index arriving first does not mean the frame can be reconstructed.
static MunitResult out_of_order(const MunitParameter params[], void *fixture)
{
    (void)params; (void)fixture;
    ChiakiFrameProcessor fp;
    chiaki_frame_processor_init(&fp, get_test_log());
    uint8_t a[] = {0, 0, 0x11, 0x12};
    uint8_t b[] = {0, 0, 0x21, 0x22};
    uint8_t parity[] = {0, 0, 0, 0};
    ChiakiTakionAVPacket last = packet(2, parity, sizeof(parity));
    ChiakiTakionAVPacket first = packet(0, a, sizeof(a));
    ChiakiTakionAVPacket second = packet(1, b, sizeof(b));
    munit_assert_int(chiaki_frame_processor_alloc_frame(&fp, &last), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &last), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_false(chiaki_frame_processor_flush_possible(&fp));
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &second), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &first), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_true(chiaki_frame_processor_flush_possible(&fp));
    uint8_t *frame;
    size_t size;
    uint8_t expected[] = {0x11, 0x12, 0x21, 0x22};
    munit_assert_int(chiaki_frame_processor_flush(&fp, &frame, &size), ==, CHIAKI_FRAME_PROCESSOR_FLUSH_RESULT_SUCCESS);
    munit_assert_size(size, ==, sizeof(expected));
    munit_assert_memory_equal(size, frame, expected);
    munit_assert_true(fp.flushed);
    munit_assert_int(chiaki_frame_processor_flush(&fp, &frame, &size), ==, CHIAKI_FRAME_PROCESSOR_FLUSH_RESULT_FAILED);
    chiaki_frame_processor_fini(&fp);
    return MUNIT_OK;
}

// A late source packet already repaired by FEC still counts as received once.
static MunitResult fec_late_source(const MunitParameter params[], void *fixture)
{
    (void)params; (void)fixture;
    ChiakiFrameProcessor fp;
    chiaki_frame_processor_init(&fp, get_test_log());
    enum { UNIT = 16 };
    uint8_t units[3 * UNIT] = {0};
    memset(units + 2, 0x11, UNIT - 2);
    memset(units + UNIT + 2, 0x22, UNIT - 2);
    munit_assert_int(chiaki_fec_encode(units, UNIT, UNIT, 2, 1), ==, CHIAKI_ERR_SUCCESS);
    ChiakiTakionAVPacket a = packet(0, units, UNIT);
    ChiakiTakionAVPacket b = packet(1, units + UNIT, UNIT);
    ChiakiTakionAVPacket fec = packet(2, units + 2 * UNIT, UNIT);
    munit_assert_int(chiaki_frame_processor_alloc_frame(&fp, &a), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &a), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &fec), ==, CHIAKI_ERR_SUCCESS);
    uint8_t *frame;
    size_t size;
    uint8_t expected[2 * (UNIT - 2)];
    memcpy(expected, units + 2, UNIT - 2);
    memcpy(expected + UNIT - 2, units + UNIT + 2, UNIT - 2);
    munit_assert_int(chiaki_frame_processor_flush(&fp, &frame, &size), ==, CHIAKI_FRAME_PROCESSOR_FLUSH_RESULT_FEC_SUCCESS);
    munit_assert_size(size, ==, sizeof(expected));
    munit_assert_memory_equal(size, frame, expected);
    munit_assert_uint(fp.units_source_received, ==, 1);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &b), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_uint(fp.units_source_received, ==, 2);
    munit_assert_memory_equal(size, frame, expected);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &b), ==, CHIAKI_ERR_INVALID_DATA);
    munit_assert_uint(fp.units_source_received, ==, 2);
    chiaki_frame_processor_fini(&fp);
    return MUNIT_OK;
}

static MunitResult invalid_index_and_incomplete(const MunitParameter params[], void *fixture)
{
    (void)params; (void)fixture;
    ChiakiFrameProcessor fp;
    chiaki_frame_processor_init(&fp, get_test_log());
    uint8_t a[] = {0, 0, 0x11, 0x12};
    ChiakiTakionAVPacket first = packet(0, a, sizeof(a));
    ChiakiTakionAVPacket invalid = packet(3, a, sizeof(a));
    munit_assert_int(chiaki_frame_processor_alloc_frame(&fp, &first), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &first), ==, CHIAKI_ERR_SUCCESS);
    munit_assert_int(chiaki_frame_processor_put_unit(&fp, &invalid), ==, CHIAKI_ERR_INVALID_DATA);
    munit_assert_false(chiaki_frame_processor_flush_possible(&fp));
    uint8_t *frame;
    size_t size;
    munit_assert_int(chiaki_frame_processor_flush(&fp, &frame, &size), ==, CHIAKI_FRAME_PROCESSOR_FLUSH_RESULT_FEC_FAILED);
    munit_assert_true(fp.flushed);
    chiaki_frame_processor_fini(&fp);
    return MUNIT_OK;
}

MunitTest tests_frameprocessor[] = {
    { "/out_of_order", out_of_order, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL },
    { "/fec_late_source", fec_late_source, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL },
    { "/invalid_index_and_incomplete", invalid_index_and_incomplete, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL },
    { NULL, NULL, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL }
};
