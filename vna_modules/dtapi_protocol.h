#ifndef DTAPI_PROTOCOL_H
#define DTAPI_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DTAPI_SCAN_POINTS_MAX 201U

typedef enum {
  DTAPI_UINT_OK,
  DTAPI_UINT_INVALID,
  DTAPI_UINT_RANGE
} dtapi_uint_status_t;

typedef struct {
  uint32_t start;
  uint32_t stop;
  uint32_t points;
} dtapi_scan_args_t;

static inline dtapi_uint_status_t dtapi_parse_uint32(const char *text, uint32_t *value) {
  if (text == NULL || value == NULL || *text == '\0') return DTAPI_UINT_INVALID;
  uint32_t parsed = 0;
  bool overflow = false;
  for (const char *p = text; *p; p++) {
    if (*p < '0' || *p > '9') return DTAPI_UINT_INVALID;
    uint32_t digit = (uint32_t)(*p - '0');
    if (!overflow) {
      if (parsed > (UINT32_MAX - digit) / 10U) overflow = true;
      else parsed = parsed * 10U + digit;
    }
  }
  if (overflow) return DTAPI_UINT_RANGE;
  *value = parsed;
  return DTAPI_UINT_OK;
}

static inline bool dtapi_scan_range_valid(uint32_t start, uint32_t stop, uint32_t points,
                                          uint32_t min_hz, uint32_t max_hz) {
  return start >= min_hz && stop > start && stop <= max_hz &&
         points >= 2U && points <= DTAPI_SCAN_POINTS_MAX &&
         (uint64_t)(stop - start) >= (uint64_t)(points - 1U);
}

static inline dtapi_uint_status_t dtapi_parse_uint32_range(const char *text, uint32_t min,
                                                            uint32_t max, uint32_t *value) {
  dtapi_uint_status_t status = dtapi_parse_uint32(text, value);
  if (status != DTAPI_UINT_OK) return status;
  return *value >= min && *value <= max ? DTAPI_UINT_OK : DTAPI_UINT_RANGE;
}

static inline dtapi_uint_status_t dtapi_parse_scan_args(int argc, char *const argv[], int first,
                                                        uint32_t min_hz, uint32_t max_hz,
                                                        dtapi_scan_args_t *scan) {
  if (argv == NULL || scan == NULL || first < 0 || argc != first + 3) return DTAPI_UINT_INVALID;

  dtapi_scan_args_t parsed;
  dtapi_uint_status_t start = dtapi_parse_uint32(argv[first], &parsed.start);
  dtapi_uint_status_t stop = dtapi_parse_uint32(argv[first + 1], &parsed.stop);
  dtapi_uint_status_t points = dtapi_parse_uint32(argv[first + 2], &parsed.points);
  if (start == DTAPI_UINT_INVALID || stop == DTAPI_UINT_INVALID || points == DTAPI_UINT_INVALID)
    return DTAPI_UINT_INVALID;
  if (start == DTAPI_UINT_RANGE || stop == DTAPI_UINT_RANGE || points == DTAPI_UINT_RANGE ||
      !dtapi_scan_range_valid(parsed.start, parsed.stop, parsed.points, min_hz, max_hz))
    return DTAPI_UINT_RANGE;
  *scan = parsed;
  return DTAPI_UINT_OK;
}

static inline bool dtapi_csv_field_valid(const char *name) {
  if (name == NULL || *name == '\0') return false;
  for (const char *p = name; *p; p++)
    if (*p == ',' || *p == '\r' || *p == '\n') return false;
  return true;
}

#define DTAPI_FILE_MAX_PAYLOAD 128U
#define DTAPI_FILE_FRAME_HEADER_SIZE 9U
#define DTAPI_FILE_FRAME_CRC_SIZE 2U
#define DTAPI_FILE_MAX_DECODED_SIZE \
  (DTAPI_FILE_FRAME_HEADER_SIZE + DTAPI_FILE_MAX_PAYLOAD + DTAPI_FILE_FRAME_CRC_SIZE)
#define DTAPI_FILE_MAX_ENCODED_SIZE \
  (DTAPI_FILE_MAX_DECODED_SIZE + DTAPI_FILE_MAX_DECODED_SIZE / 254U + 1U)
#define DTAPI_FILE_MAX_WIRE_SIZE (DTAPI_FILE_MAX_ENCODED_SIZE + 1U)

typedef enum {
  DTAPI_FILE_OP_LIST = 1,
  DTAPI_FILE_OP_STAT,
  DTAPI_FILE_OP_GET,
  DTAPI_FILE_OP_PUT_BEGIN,
  DTAPI_FILE_OP_PUT_DATA,
  DTAPI_FILE_OP_PUT_END,
  DTAPI_FILE_OP_ABORT,
  DTAPI_FILE_OP_DELETE,
  DTAPI_FILE_OP_MKDIR,
  DTAPI_FILE_OP_ACK = 0x80,
  DTAPI_FILE_OP_NAK = 0x81,
  DTAPI_FILE_OP_DATA = 0x82
} dtapi_file_operation_t;

typedef enum {
  DTAPI_FILE_CODEC_OK,
  DTAPI_FILE_CODEC_INVALID,
  DTAPI_FILE_CODEC_RANGE,
  DTAPI_FILE_CODEC_NO_SPACE,
  DTAPI_FILE_CODEC_CRC
} dtapi_file_codec_status_t;

typedef enum {
  DTAPI_FILE_ERR_OK,
  DTAPI_FILE_ERR_ARGUMENT,
  DTAPI_FILE_ERR_CRC,
  DTAPI_FILE_ERR_SIZE,
  DTAPI_FILE_ERR_ORDER,
  DTAPI_FILE_ERR_PATH,
  DTAPI_FILE_ERR_EXISTS,
  DTAPI_FILE_ERR_BUSY,
  DTAPI_FILE_ERR_IO,
  DTAPI_FILE_ERR_STATE,
  DTAPI_FILE_ERR_TIMEOUT,
  DTAPI_FILE_ERR_TOO_LARGE,
  DTAPI_FILE_ERR_IS_DIRECTORY
} dtapi_file_error_t;

typedef struct {
  uint8_t operation;
  uint16_t sequence;
  uint32_t offset;
  uint16_t payload_length;
  uint8_t payload[DTAPI_FILE_MAX_PAYLOAD];
} dtapi_file_frame_t;

static inline dtapi_file_error_t dtapi_file_path_request_error(
    const dtapi_file_frame_t *frame, dtapi_file_operation_t operation) {
  if (frame == NULL || (operation != DTAPI_FILE_OP_DELETE &&
                        operation != DTAPI_FILE_OP_MKDIR) ||
      frame->operation != (uint8_t)operation ||
      frame->payload_length > DTAPI_FILE_MAX_PAYLOAD)
    return DTAPI_FILE_ERR_ARGUMENT;
  if (frame->sequence != 1U || frame->offset != 0U)
    return DTAPI_FILE_ERR_STATE;
  return frame->payload_length ? DTAPI_FILE_ERR_OK : DTAPI_FILE_ERR_PATH;
}

typedef enum {
  DTAPI_FILE_BLOCK_ACCEPT,
  DTAPI_FILE_BLOCK_DUPLICATE,
  DTAPI_FILE_BLOCK_ORDER_ERROR,
  DTAPI_FILE_BLOCK_SIZE_ERROR
} dtapi_file_block_status_t;

typedef struct {
  uint32_t expected_size;
  uint32_t written;
  uint16_t expected_sequence;
  uint16_t last_sequence;
  uint32_t last_offset;
  uint16_t last_length;
  bool has_last;
} dtapi_file_put_state_t;

static inline void dtapi_file_put_state_init(dtapi_file_put_state_t *state,
                                              uint32_t expected_size,
                                              uint16_t begin_sequence) {
  state->expected_size = expected_size;
  state->written = 0U;
  state->expected_sequence = (uint16_t)(begin_sequence + 1U);
  state->last_sequence = 0U;
  state->last_offset = 0U;
  state->last_length = 0U;
  state->has_last = false;
}

static inline dtapi_file_block_status_t dtapi_file_put_check(
    const dtapi_file_put_state_t *state, const dtapi_file_frame_t *frame) {
  if (frame->operation != DTAPI_FILE_OP_PUT_DATA ||
      frame->payload_length > DTAPI_FILE_MAX_PAYLOAD)
    return DTAPI_FILE_BLOCK_SIZE_ERROR;
  if (state->has_last && frame->sequence == state->last_sequence &&
      frame->offset == state->last_offset && frame->payload_length == state->last_length)
    return DTAPI_FILE_BLOCK_DUPLICATE;
  if (frame->sequence != state->expected_sequence || frame->offset != state->written)
    return DTAPI_FILE_BLOCK_ORDER_ERROR;
  if (!frame->payload_length || state->written > state->expected_size ||
      frame->payload_length > state->expected_size - state->written)
    return DTAPI_FILE_BLOCK_SIZE_ERROR;
  return DTAPI_FILE_BLOCK_ACCEPT;
}

static inline bool dtapi_file_put_data_matches(const dtapi_file_frame_t *frame,
                                                const uint8_t *stored,
                                                uint16_t stored_length) {
  if (frame == NULL || stored == NULL || frame->payload_length != stored_length) return false;
  for (uint16_t i = 0; i < stored_length; i++)
    if (frame->payload[i] != stored[i]) return false;
  return true;
}

static inline void dtapi_file_put_commit(dtapi_file_put_state_t *state,
                                          const dtapi_file_frame_t *frame) {
  state->last_sequence = frame->sequence;
  state->last_offset = frame->offset;
  state->last_length = frame->payload_length;
  state->has_last = true;
  state->written += frame->payload_length;
  state->expected_sequence++;
}

static inline uint16_t dtapi_file_crc16(const uint8_t *data, size_t length) {
  uint16_t crc = 0xFFFFU;
  for (size_t i = 0; i < length; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (uint8_t bit = 0; bit < 8U; bit++)
      crc = (crc & 0x8000U) ? (uint16_t)((crc << 1) ^ 0x1021U) : (uint16_t)(crc << 1);
  }
  return crc;
}

static inline dtapi_file_codec_status_t dtapi_file_cobs_encode(const uint8_t *input,
                                                                size_t input_length,
                                                                uint8_t *output,
                                                                size_t output_capacity,
                                                                size_t *output_length) {
  if ((input == NULL && input_length != 0U) || output == NULL || output_length == NULL)
    return DTAPI_FILE_CODEC_INVALID;
  if (output_capacity == 0U) return DTAPI_FILE_CODEC_NO_SPACE;

  size_t code_index = 0;
  size_t write_index = 1;
  uint8_t code = 1;
  for (size_t read_index = 0; read_index < input_length; read_index++) {
    if (input[read_index] == 0U) {
      output[code_index] = code;
      code_index = write_index;
      if (write_index >= output_capacity) return DTAPI_FILE_CODEC_NO_SPACE;
      write_index++;
      code = 1;
    } else {
      if (write_index >= output_capacity) return DTAPI_FILE_CODEC_NO_SPACE;
      output[write_index++] = input[read_index];
      code++;
      if (code == 0xFFU) {
        output[code_index] = code;
        code_index = write_index;
        if (write_index >= output_capacity) return DTAPI_FILE_CODEC_NO_SPACE;
        write_index++;
        code = 1;
      }
    }
  }
  output[code_index] = code;
  *output_length = write_index;
  return DTAPI_FILE_CODEC_OK;
}

static inline dtapi_file_codec_status_t dtapi_file_cobs_decode(const uint8_t *input,
                                                                size_t input_length,
                                                                uint8_t *output,
                                                                size_t output_capacity,
                                                                size_t *output_length) {
  if (input == NULL || input_length == 0U || output == NULL || output_length == NULL)
    return DTAPI_FILE_CODEC_INVALID;

  size_t read_index = 0;
  size_t write_index = 0;
  while (read_index < input_length) {
    uint8_t code = input[read_index++];
    if (code == 0U) return DTAPI_FILE_CODEC_INVALID;
    size_t copy_length = (size_t)code - 1U;
    if (copy_length > input_length - read_index) return DTAPI_FILE_CODEC_INVALID;
    if (copy_length > output_capacity - write_index) return DTAPI_FILE_CODEC_NO_SPACE;
    for (size_t i = 0; i < copy_length; i++) {
      uint8_t value = input[read_index++];
      if (value == 0U) return DTAPI_FILE_CODEC_INVALID;
      output[write_index++] = value;
    }
    if (code != 0xFFU && read_index < input_length) {
      if (write_index >= output_capacity) return DTAPI_FILE_CODEC_NO_SPACE;
      output[write_index++] = 0U;
    }
  }
  *output_length = write_index;
  return DTAPI_FILE_CODEC_OK;
}

static inline dtapi_file_codec_status_t dtapi_file_frame_encode(const dtapi_file_frame_t *frame,
                                                                 uint8_t *wire,
                                                                 size_t wire_capacity,
                                                                 size_t *wire_length) {
  if (frame == NULL || wire == NULL || wire_length == NULL)
    return DTAPI_FILE_CODEC_INVALID;
  if (frame->payload_length > DTAPI_FILE_MAX_PAYLOAD) return DTAPI_FILE_CODEC_RANGE;
  if (wire_capacity == 0U) return DTAPI_FILE_CODEC_NO_SPACE;

  uint8_t decoded[DTAPI_FILE_MAX_DECODED_SIZE];
  decoded[0] = frame->operation;
  decoded[1] = (uint8_t)frame->sequence;
  decoded[2] = (uint8_t)(frame->sequence >> 8);
  decoded[3] = (uint8_t)frame->offset;
  decoded[4] = (uint8_t)(frame->offset >> 8);
  decoded[5] = (uint8_t)(frame->offset >> 16);
  decoded[6] = (uint8_t)(frame->offset >> 24);
  decoded[7] = (uint8_t)frame->payload_length;
  decoded[8] = (uint8_t)(frame->payload_length >> 8);
  for (uint16_t i = 0; i < frame->payload_length; i++) decoded[9U + i] = frame->payload[i];
  size_t content_length = DTAPI_FILE_FRAME_HEADER_SIZE + frame->payload_length;
  uint16_t crc = dtapi_file_crc16(decoded, content_length);
  decoded[content_length] = (uint8_t)crc;
  decoded[content_length + 1U] = (uint8_t)(crc >> 8);

  size_t encoded_length = 0;
  dtapi_file_codec_status_t status = dtapi_file_cobs_encode(
      decoded, content_length + DTAPI_FILE_FRAME_CRC_SIZE, wire,
      wire_capacity - 1U, &encoded_length);
  if (status != DTAPI_FILE_CODEC_OK) return status;
  wire[encoded_length] = 0U;
  *wire_length = encoded_length + 1U;
  return DTAPI_FILE_CODEC_OK;
}

static inline dtapi_file_codec_status_t dtapi_file_frame_decode(const uint8_t *wire,
                                                                 size_t wire_length,
                                                                 dtapi_file_frame_t *frame) {
  if (wire == NULL || frame == NULL || wire_length == 0U)
    return DTAPI_FILE_CODEC_INVALID;
  if (wire_length > DTAPI_FILE_MAX_WIRE_SIZE) return DTAPI_FILE_CODEC_RANGE;
  if (wire[wire_length - 1U] != 0U) return DTAPI_FILE_CODEC_INVALID;

  uint8_t decoded[DTAPI_FILE_MAX_DECODED_SIZE];
  size_t decoded_length = 0;
  dtapi_file_codec_status_t status = dtapi_file_cobs_decode(
      wire, wire_length - 1U, decoded, sizeof(decoded), &decoded_length);
  if (status != DTAPI_FILE_CODEC_OK) return status;
  if (decoded_length < DTAPI_FILE_FRAME_HEADER_SIZE + DTAPI_FILE_FRAME_CRC_SIZE)
    return DTAPI_FILE_CODEC_INVALID;

  uint16_t payload_length = (uint16_t)decoded[7] | ((uint16_t)decoded[8] << 8);
  if (payload_length > DTAPI_FILE_MAX_PAYLOAD) return DTAPI_FILE_CODEC_RANGE;
  size_t content_length = DTAPI_FILE_FRAME_HEADER_SIZE + payload_length;
  if (decoded_length != content_length + DTAPI_FILE_FRAME_CRC_SIZE)
    return DTAPI_FILE_CODEC_INVALID;
  uint16_t expected_crc = (uint16_t)decoded[content_length] |
                          ((uint16_t)decoded[content_length + 1U] << 8);
  if (dtapi_file_crc16(decoded, content_length) != expected_crc)
    return DTAPI_FILE_CODEC_CRC;

  frame->operation = decoded[0];
  frame->sequence = (uint16_t)decoded[1] | ((uint16_t)decoded[2] << 8);
  frame->offset = (uint32_t)decoded[3] | ((uint32_t)decoded[4] << 8) |
                  ((uint32_t)decoded[5] << 16) | ((uint32_t)decoded[6] << 24);
  frame->payload_length = payload_length;
  for (uint16_t i = 0; i < payload_length; i++) frame->payload[i] = decoded[9U + i];
  return DTAPI_FILE_CODEC_OK;
}

#endif