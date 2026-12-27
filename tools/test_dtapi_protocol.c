#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../vna_modules/dtapi_protocol.h"

static int failures;

static void check(const char *name, bool condition) {
  printf("  %s %s\n", condition ? "ok  " : "FAIL", name);
  if (!condition) failures++;
}

int main(void) {
  uint32_t value = 0;
  dtapi_scan_args_t scan;
  char *scan_command[] = {"scan", "50000", "2700000000", "201"};
  check("minimum frequency and 2 points accepted",
        dtapi_scan_range_valid(50000U, 50001U, 2U, 50000U, 2700000000U));
  check("maximum H4 frequency and 201 points accepted",
        dtapi_scan_range_valid(50000U, 2700000000U, 201U, 50000U, 2700000000U));
  check("stop must exceed start",
        !dtapi_scan_range_valid(50000U, 50000U, 2U, 50000U, 2700000000U));
  check("range must fit strictly increasing points",
        !dtapi_scan_range_valid(50000U, 50001U, 3U, 50000U, 2700000000U));
  check("point count lower bound", !dtapi_scan_range_valid(50000U, 50001U, 1U, 50000U, 2700000000U));
  check("point count upper bound", !dtapi_scan_range_valid(50000U, 50001U, 202U, 50000U, 2700000000U));
  check("Companion range above H4 hardware maximum rejected",
        !dtapi_scan_range_valid(50000U, 3000000000U, 201U, 50000U, 2700000000U));

  check("decimal UINT32 maximum parsed",
        dtapi_parse_uint32("4294967295", &value) == DTAPI_UINT_OK && value == UINT32_MAX);
  check("uint32 overflow distinguished",
        dtapi_parse_uint32("4294967296", &value) == DTAPI_UINT_RANGE);
  check("very long integer overflow detected",
        dtapi_parse_uint32("999999999999999999999999999999999999999", &value) == DTAPI_UINT_RANGE);
  check("non-decimal argument rejected", dtapi_parse_uint32("50k", &value) == DTAPI_UINT_INVALID);
  check("sign rejected", dtapi_parse_uint32("-1", &value) == DTAPI_UINT_INVALID);
  check("integer range accepted",
        dtapi_parse_uint32_range("75", 50U, 75U, &value) == DTAPI_UINT_OK && value == 75U);
  check("integer outside range rejected",
        dtapi_parse_uint32_range("76", 50U, 75U, &value) == DTAPI_UINT_RANGE);

  check("scan command arguments parsed as a validated request",
        dtapi_parse_scan_args(4, scan_command, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_OK &&
        scan.start == 50000U && scan.stop == 2700000000U && scan.points == 201U);
  char *invalid_scan[] = {"scan", "50k", "2700000000", "201"};
  check("invalid scan number distinguished from range errors",
        dtapi_parse_scan_args(4, invalid_scan, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_INVALID);
  char *out_of_range_scan[] = {"scan", "50000", "3000000000", "201"};
  check("scan hardware limit reported as range error",
        dtapi_parse_scan_args(4, out_of_range_scan, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_RANGE);
  check("scan argument count validated before parsing",
        dtapi_parse_scan_args(3, scan_command, 1, 50000U, 2700000000U, &scan) == DTAPI_UINT_INVALID);

  check("invalid CSV field delimiter rejected",
        !dtapi_csv_field_valid("bad,band") && !dtapi_csv_field_valid("bad\nband"));
  check("normal choke band name accepted", dtapi_csv_field_valid("20m"));

  dtapi_file_frame_t frame = {0};
  frame.operation = DTAPI_FILE_OP_PUT_DATA;
  frame.sequence = 0x1234U;
  frame.offset = 0x01020304U;
  frame.payload_length = 6U;
  const uint8_t sample[] = {0U, 1U, 0xFFU, 0U, 42U, 0x80U};
  memcpy(frame.payload, sample, sizeof(sample));
  uint8_t wire[DTAPI_FILE_MAX_WIRE_SIZE];
  size_t wire_length = 0;
  dtapi_file_frame_t decoded = {0};
  check("COBS frame round-trips zero bytes and metadata",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) == DTAPI_FILE_CODEC_OK &&
        dtapi_file_frame_decode(wire, wire_length, &decoded) == DTAPI_FILE_CODEC_OK &&
        decoded.operation == frame.operation && decoded.sequence == frame.sequence &&
        decoded.offset == frame.offset && decoded.payload_length == frame.payload_length &&
        memcmp(decoded.payload, frame.payload, frame.payload_length) == 0);

  frame.payload_length = DTAPI_FILE_MAX_PAYLOAD;
  for (uint16_t i = 0; i < frame.payload_length; i++) frame.payload[i] = (uint8_t)i;
  check("maximum payload frame round-trips within wire bound",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) == DTAPI_FILE_CODEC_OK &&
        wire_length <= DTAPI_FILE_MAX_WIRE_SIZE &&
        dtapi_file_frame_decode(wire, wire_length, &decoded) == DTAPI_FILE_CODEC_OK &&
        decoded.payload_length == DTAPI_FILE_MAX_PAYLOAD &&
        memcmp(decoded.payload, frame.payload, frame.payload_length) == 0);

  uint8_t bad_crc_wire[DTAPI_FILE_MAX_WIRE_SIZE];
  uint8_t raw[DTAPI_FILE_MAX_DECODED_SIZE];
  size_t raw_length = 0;
  size_t bad_crc_length = 0;
  bool bad_crc_ready = dtapi_file_cobs_decode(wire, wire_length - 1U, raw, sizeof(raw),
                                              &raw_length) == DTAPI_FILE_CODEC_OK;
  if (bad_crc_ready) {
    raw[raw_length - 1U] ^= 1U;
    bad_crc_ready = dtapi_file_cobs_encode(raw, raw_length, bad_crc_wire,
                                           sizeof(bad_crc_wire) - 1U,
                                           &bad_crc_length) == DTAPI_FILE_CODEC_OK;
    if (bad_crc_ready) bad_crc_wire[bad_crc_length++] = 0U;
  }
  check("frame with invalid CRC is rejected",
        bad_crc_ready && dtapi_file_frame_decode(bad_crc_wire, bad_crc_length, &decoded) ==
                             DTAPI_FILE_CODEC_CRC);
  check("incomplete frame without delimiter is rejected",
        dtapi_file_frame_decode(wire, wire_length - 1U, &decoded) == DTAPI_FILE_CODEC_INVALID);
  uint8_t malformed_wire[] = {0x03U, 0x7AU, 0U};
  check("malformed COBS frame is rejected",
        dtapi_file_frame_decode(malformed_wire, sizeof(malformed_wire), &decoded) ==
            DTAPI_FILE_CODEC_INVALID);
  uint8_t oversized_wire[DTAPI_FILE_MAX_WIRE_SIZE + 1U] = {0};
  check("oversized wire frame is rejected",
        dtapi_file_frame_decode(oversized_wire, sizeof(oversized_wire), &decoded) ==
            DTAPI_FILE_CODEC_RANGE);
  frame.payload_length = DTAPI_FILE_MAX_PAYLOAD + 1U;
  check("payload above protocol maximum is rejected",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) ==
            DTAPI_FILE_CODEC_RANGE);
  frame.payload_length = 0U;
  frame.operation = DTAPI_FILE_OP_ABORT;
  check("empty control frame round-trips",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) == DTAPI_FILE_CODEC_OK &&
        dtapi_file_frame_decode(wire, wire_length, &decoded) == DTAPI_FILE_CODEC_OK &&
        decoded.operation == DTAPI_FILE_OP_ABORT && decoded.payload_length == 0U);

  check("DELETE operation uses wire code 0x08", DTAPI_FILE_OP_DELETE == 0x08U);
  check("MKDIR operation uses wire code 0x09", DTAPI_FILE_OP_MKDIR == 0x09U);
  check("is-directory error uses wire code 12", DTAPI_FILE_ERR_IS_DIRECTORY == 12U);
  frame.operation = DTAPI_FILE_OP_DELETE;
  frame.sequence = 1U;
  frame.offset = 0U;
  frame.payload_length = 7U;
  memcpy(frame.payload, "old.bin", frame.payload_length);
  check("DELETE path request is accepted",
        dtapi_file_path_request_error(&frame, DTAPI_FILE_OP_DELETE) == DTAPI_FILE_ERR_OK);
  check("DELETE path request round-trips with its wire code",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) == DTAPI_FILE_CODEC_OK &&
        dtapi_file_frame_decode(wire, wire_length, &decoded) == DTAPI_FILE_CODEC_OK &&
        decoded.operation == DTAPI_FILE_OP_DELETE && decoded.sequence == 1U &&
        decoded.offset == 0U && decoded.payload_length == frame.payload_length &&
        memcmp(decoded.payload, frame.payload, frame.payload_length) == 0);
  frame.sequence = 0U;
  check("path operation rejects an unexpected sequence",
        dtapi_file_path_request_error(&frame, DTAPI_FILE_OP_DELETE) == DTAPI_FILE_ERR_STATE);
  frame.sequence = 1U;
  frame.offset = 1U;
  check("path operation rejects a nonzero offset",
        dtapi_file_path_request_error(&frame, DTAPI_FILE_OP_DELETE) == DTAPI_FILE_ERR_STATE);
  frame.operation = DTAPI_FILE_OP_MKDIR;
  frame.offset = 0U;
  frame.payload_length = 0U;
  check("path operation rejects an empty path",
        dtapi_file_path_request_error(&frame, DTAPI_FILE_OP_MKDIR) == DTAPI_FILE_ERR_PATH);
  frame.payload_length = 7U;
  check("MKDIR path request is accepted",
        dtapi_file_path_request_error(&frame, DTAPI_FILE_OP_MKDIR) == DTAPI_FILE_ERR_OK);
  check("MKDIR path request round-trips with its wire code",
        dtapi_file_frame_encode(&frame, wire, sizeof(wire), &wire_length) == DTAPI_FILE_CODEC_OK &&
        dtapi_file_frame_decode(wire, wire_length, &decoded) == DTAPI_FILE_CODEC_OK &&
        decoded.operation == DTAPI_FILE_OP_MKDIR && decoded.sequence == 1U &&
        decoded.offset == 0U && decoded.payload_length == frame.payload_length &&
        memcmp(decoded.payload, frame.payload, frame.payload_length) == 0);
  check("insufficient output capacity is reported",
        dtapi_file_frame_encode(&frame, wire, 1U, &wire_length) ==
            DTAPI_FILE_CODEC_NO_SPACE);

  dtapi_file_put_state_t put_state;
  dtapi_file_frame_t block = {0};
  dtapi_file_put_state_init(&put_state, 5U, 0U);
  block.operation = DTAPI_FILE_OP_PUT_DATA;
  block.sequence = 1U;
  block.offset = 0U;
  block.payload_length = 3U;
  block.payload[0] = 1U;
  block.payload[1] = 0U;
  block.payload[2] = 3U;
  check("first upload block is accepted in order",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_ACCEPT);
  dtapi_file_put_commit(&put_state, &block);
  check("identical retransmission is acknowledged as duplicate",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_DUPLICATE &&
        put_state.written == 3U);
  uint8_t saved_block[] = {1U, 0U, 3U};
  check("duplicate block data is verified against the staged contents",
        dtapi_file_put_data_matches(&block, saved_block, sizeof(saved_block)));
  saved_block[2] = 4U;
  check("duplicate with different staged bytes is rejected",
        !dtapi_file_put_data_matches(&block, saved_block, sizeof(saved_block)));
  saved_block[2] = 3U;
  block.sequence = 3U;
  block.offset = 3U;
  check("out-of-order upload block is rejected",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_ORDER_ERROR);
  block.sequence = 2U;
  block.payload_length = 3U;
  check("block extending beyond declared file size is rejected",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_SIZE_ERROR);
  block.sequence = 2U;
  block.offset = 3U;
  block.payload_length = 0U;
  check("empty upload block is rejected",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_SIZE_ERROR);
  block.payload_length = DTAPI_FILE_MAX_PAYLOAD + 1U;
  check("oversized upload block is rejected",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_SIZE_ERROR);
  block.sequence = 1U;
  block.offset = 0U;
  block.payload_length = 3U;
  block.payload[2] = 4U;
  check("duplicate sequence with different data is not acknowledged",
        dtapi_file_put_check(&put_state, &block) == DTAPI_FILE_BLOCK_DUPLICATE &&
        !dtapi_file_put_data_matches(&block, saved_block, sizeof(saved_block)));

  printf("\n%s: %d failure(s)\n", failures ? "FAILED" : "ALL PASSED", failures);
  return failures != 0;
}