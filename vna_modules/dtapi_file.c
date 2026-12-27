#include "nanovna.h"
#include "dtapi.h"
#include "dtapi_protocol.h"
#include "sd_manager.h"

#include <string.h>

#define DTAPI_FILE_CODE DTAPI_PARTB_CODE
#define DTAPI_FILE_PATH_MAX 126U
#define DTAPI_FILE_LIST_PAGE 2U
#define DTAPI_FILE_SESSION_TIMEOUT_MS 30000U
#define DTAPI_FILE_ACK_TIMEOUT_MS 2000U
#define DTAPI_FILE_ACK_RETRIES 3U
#define DTAPI_FILE_TEMP_ATTEMPTS 32U

typedef enum {
  DTAPI_FILE_RX_OK,
  DTAPI_FILE_RX_TIMEOUT,
  DTAPI_FILE_RX_INVALID,
  DTAPI_FILE_RX_CRC,
  DTAPI_FILE_RX_TOO_LARGE
} dtapi_file_rx_status_t;

static dtapi_file_frame_t request_frame;
static dtapi_file_frame_t response_frame;
static dtapi_file_put_state_t put_state;
static sd_manager_entry_t list_entries[DTAPI_FILE_LIST_PAGE];
static bool upload_active;
static bool upload_overwrite;
static bool completed_upload;
static uint16_t completed_sequence;
static uint32_t completed_size;
static char upload_stage[13];
static char upload_backup[13];
static uint16_t next_temp_id;

static DTAPI_FILE_CODE uint8_t dtapi_file_upper(uint8_t value) {
  return value >= 'a' && value <= 'z' ? (uint8_t)(value - 'a' + 'A') : value;
}

static DTAPI_FILE_CODE bool dtapi_file_reserved_path(const char *path) {
  if (strchr(path, '/') != NULL || strlen(path) != 12U) return false;
  if (dtapi_file_upper((uint8_t)path[0]) != 'D' ||
      dtapi_file_upper((uint8_t)path[1]) != 'T' ||
      dtapi_file_upper((uint8_t)path[2]) != 'A' ||
      dtapi_file_upper((uint8_t)path[3]) != 'P' || path[8] != '.') return false;
  for (uint8_t i = 4; i < 8; i++) {
    uint8_t c = dtapi_file_upper((uint8_t)path[i]);
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return false;
  }
  uint8_t ext0 = dtapi_file_upper((uint8_t)path[9]);
  uint8_t ext1 = dtapi_file_upper((uint8_t)path[10]);
  uint8_t ext2 = dtapi_file_upper((uint8_t)path[11]);
  return (ext0 == 'T' && ext1 == 'M' && ext2 == 'P') ||
         (ext0 == 'B' && ext1 == 'A' && ext2 == 'K');
}

static DTAPI_FILE_CODE bool dtapi_file_path(const uint8_t *input, uint16_t length,
                                             char *output, bool allow_root) {
  if (length == 0U) {
    if (!allow_root) return false;
    output[0] = '\0';
    return true;
  }
  if (input == NULL || length > DTAPI_FILE_PATH_MAX || input[0] == '/' || input[length - 1U] == '/')
    return false;
  uint16_t segment_start = 0;
  for (uint16_t i = 0; i < length; i++) {
    uint8_t c = input[i];
    if (c < 0x20U || c == 0x7FU || c == '\\' || c == ':' || c == '\0') return false;
    if (c == '/') {
      uint16_t segment_length = (uint16_t)(i - segment_start);
      if (!segment_length || (segment_length == 1U && input[segment_start] == '.') ||
          (segment_length == 2U && input[segment_start] == '.' && input[segment_start + 1U] == '.'))
        return false;
      segment_start = (uint16_t)(i + 1U);
    }
    output[i] = (char)c;
  }
  uint16_t segment_length = (uint16_t)(length - segment_start);
  if (!segment_length || (segment_length == 1U && input[segment_start] == '.') ||
      (segment_length == 2U && input[segment_start] == '.' && input[segment_start + 1U] == '.'))
    return false;
  output[length] = '\0';
  return !dtapi_file_reserved_path(output);
}

static DTAPI_FILE_CODE void dtapi_file_send(void) {
  uint8_t wire_buffer[DTAPI_FILE_MAX_WIRE_SIZE];
  size_t wire_length = 0;
  if (dtapi_file_frame_encode(&response_frame, wire_buffer, sizeof(wire_buffer), &wire_length) ==
      DTAPI_FILE_CODEC_OK)
    shell_write(wire_buffer, (uint32_t)wire_length);
}

static DTAPI_FILE_CODE void dtapi_file_reply(uint8_t operation, uint16_t sequence,
                                              uint32_t offset, uint8_t error) {
  response_frame.operation = operation;
  response_frame.sequence = sequence;
  response_frame.offset = offset;
  response_frame.payload_length = 1U;
  response_frame.payload[0] = error;
  dtapi_file_send();
}

static DTAPI_FILE_CODE void dtapi_file_nak(uint16_t sequence, uint32_t offset,
                                            dtapi_file_error_t error) {
  dtapi_file_reply(DTAPI_FILE_OP_NAK, sequence, offset, (uint8_t)error);
}

static DTAPI_FILE_CODE void dtapi_file_ack(uint16_t sequence, uint32_t offset) {
  response_frame.operation = DTAPI_FILE_OP_ACK;
  response_frame.sequence = sequence;
  response_frame.offset = offset;
  response_frame.payload_length = 0U;
  dtapi_file_send();
}

static DTAPI_FILE_CODE char *dtapi_file_upload_target(void) {
  return (char *)&response_frame.payload[1];
}

static DTAPI_FILE_CODE void dtapi_file_reset_upload(void) {
  upload_active = false;
  upload_overwrite = false;
  dtapi_file_upload_target()[0] = '\0';
  upload_stage[0] = '\0';
  upload_backup[0] = '\0';
  memset(&put_state, 0, sizeof(put_state));
}

static DTAPI_FILE_CODE void dtapi_file_abort_upload(void) {
  if (upload_active) (void)sd_manager_delete(upload_stage);
  dtapi_file_reset_upload();
}

static DTAPI_FILE_CODE dtapi_file_rx_status_t dtapi_file_receive(
    dtapi_file_frame_t *frame, uint32_t timeout_ms) {
  uint8_t wire_buffer[DTAPI_FILE_MAX_WIRE_SIZE];
  size_t wire_length = 0;
  uint32_t elapsed = 0;
  bool overflow = false;
  for (;;) {
    uint8_t byte;
    if (shell_read(&byte, 1U) > 0) {
      elapsed = 0;
      if (byte == 0U) {
        if (overflow) return DTAPI_FILE_RX_TOO_LARGE;
        if (!wire_length) continue;
        wire_buffer[wire_length++] = 0U;
        dtapi_file_codec_status_t status = dtapi_file_frame_decode(wire_buffer, wire_length, frame);
        if (status == DTAPI_FILE_CODEC_OK) return DTAPI_FILE_RX_OK;
        if (status == DTAPI_FILE_CODEC_CRC) return DTAPI_FILE_RX_CRC;
        if (status == DTAPI_FILE_CODEC_RANGE) return DTAPI_FILE_RX_TOO_LARGE;
        return DTAPI_FILE_RX_INVALID;
      }
      if (!overflow) {
        if (wire_length >= sizeof(wire_buffer) - 1U) overflow = true;
        else wire_buffer[wire_length++] = byte;
      }
    } else {
      if (elapsed >= timeout_ms) return DTAPI_FILE_RX_TIMEOUT;
      chThdSleepMilliseconds(1);
      elapsed++;
    }
  }
}

static DTAPI_FILE_CODE bool dtapi_file_wait_data_ack(const dtapi_file_frame_t *frame) {
  for (uint8_t attempt = 0; attempt < DTAPI_FILE_ACK_RETRIES; attempt++) {
    response_frame = *frame;
    dtapi_file_send();
    dtapi_file_rx_status_t status = dtapi_file_receive(&request_frame, DTAPI_FILE_ACK_TIMEOUT_MS);
    if (status == DTAPI_FILE_RX_TIMEOUT) continue;
    if (status == DTAPI_FILE_RX_CRC) {
      dtapi_file_nak(frame->sequence, frame->offset, DTAPI_FILE_ERR_CRC);
      continue;
    }
    if (status != DTAPI_FILE_RX_OK) {
      dtapi_file_nak(frame->sequence, frame->offset, DTAPI_FILE_ERR_ARGUMENT);
      continue;
    }
    if (request_frame.operation == DTAPI_FILE_OP_ABORT && request_frame.payload_length == 0U) {
      dtapi_file_abort_upload();
      dtapi_file_ack(request_frame.sequence, request_frame.offset);
      return false;
    }
    if (request_frame.sequence == frame->sequence && request_frame.offset == frame->offset &&
        request_frame.operation == DTAPI_FILE_OP_ACK && request_frame.payload_length == 0U)
      return true;
    if (request_frame.sequence == frame->sequence && request_frame.offset == frame->offset &&
        request_frame.operation == DTAPI_FILE_OP_NAK)
      continue;
    dtapi_file_nak(frame->sequence, frame->offset, DTAPI_FILE_ERR_ORDER);
  }
  dtapi_file_nak(frame->sequence, frame->offset, DTAPI_FILE_ERR_TIMEOUT);
  return false;
}

static DTAPI_FILE_CODE dtapi_file_error_t dtapi_file_map_result(FRESULT result) {
  if (result == FR_INVALID_NAME || result == FR_INVALID_PARAMETER || result == FR_NO_FILE ||
      result == FR_NO_PATH) return DTAPI_FILE_ERR_PATH;
  if (result == FR_EXIST || result == FR_DENIED) return DTAPI_FILE_ERR_EXISTS;
  if (result == FR_NOT_READY || result == FR_NOT_ENABLED) return DTAPI_FILE_ERR_IO;
  return DTAPI_FILE_ERR_IO;
}

static DTAPI_FILE_CODE void dtapi_file_make_temp(uint16_t id, const char *extension,
                                                  char *path) {
  static const char hex[] = "0123456789ABCDEF";
  memcpy(path, "DTAP", 4U);
  path[4] = hex[(id >> 12) & 0x0FU];
  path[5] = hex[(id >> 8) & 0x0FU];
  path[6] = hex[(id >> 4) & 0x0FU];
  path[7] = hex[id & 0x0FU];
  path[8] = '.';
  memcpy(path + 9U, extension, 3U);
  path[12] = '\0';
}

static DTAPI_FILE_CODE FRESULT dtapi_file_choose_temp(char *stage, char *backup) {
  FILINFO info;
  for (uint8_t attempt = 0; attempt < DTAPI_FILE_TEMP_ATTEMPTS; attempt++) {
    uint16_t id = next_temp_id++;
    dtapi_file_make_temp(id, "TMP", stage);
    dtapi_file_make_temp(id, "BAK", backup);
    FRESULT stage_result = sd_manager_stat(stage, &info);
    FRESULT backup_result = sd_manager_stat(backup, &info);
    if (stage_result == FR_NO_FILE && backup_result == FR_NO_FILE) return FR_OK;
    if ((stage_result != FR_OK && stage_result != FR_NO_FILE) ||
        (backup_result != FR_OK && backup_result != FR_NO_FILE))
      return stage_result != FR_OK && stage_result != FR_NO_FILE ? stage_result : backup_result;
  }
  return FR_EXIST;
}

static DTAPI_FILE_CODE void dtapi_file_handle_list(const dtapi_file_frame_t *request) {
  uint16_t request_sequence = request->sequence;
  uint32_t first_index = request->offset;
  char path[DTAPI_FILE_PATH_MAX + 1U];
  if (!dtapi_file_path(request->payload, request->payload_length, path, true)) {
    dtapi_file_nak(request_sequence, first_index, DTAPI_FILE_ERR_PATH);
    return;
  }
  uint32_t index = first_index;
  for (;;) {
    UINT count = 0;
    FRESULT result = sd_manager_list(path, index, list_entries, DTAPI_FILE_LIST_PAGE, &count);
    if (result != FR_OK) {
      dtapi_file_nak(request_sequence, index, dtapi_file_map_result(result));
      return;
    }
    for (UINT i = 0; i < count; i++) {
      sd_manager_entry_t *entry = &list_entries[i];
      size_t name_length = strlen((const char *)entry->name);
      if (name_length + 5U > DTAPI_FILE_MAX_PAYLOAD || entry->size > UINT32_MAX) {
        dtapi_file_nak(request_sequence, index, DTAPI_FILE_ERR_TOO_LARGE);
        return;
      }
      response_frame.operation = DTAPI_FILE_OP_DATA;
      response_frame.sequence = (uint16_t)(request_sequence + (uint16_t)(index - first_index));
      response_frame.offset = index;
      response_frame.payload_length = (uint16_t)(name_length + 5U);
      response_frame.payload[0] = entry->attributes;
      uint32_t size = (uint32_t)entry->size;
      response_frame.payload[1] = (uint8_t)size;
      response_frame.payload[2] = (uint8_t)(size >> 8);
      response_frame.payload[3] = (uint8_t)(size >> 16);
      response_frame.payload[4] = (uint8_t)(size >> 24);
      memcpy(response_frame.payload + 5U, entry->name, name_length);
      if (!dtapi_file_wait_data_ack(&response_frame)) return;
      if (index == UINT32_MAX) {
        dtapi_file_nak(request_sequence, index, DTAPI_FILE_ERR_SIZE);
        return;
      }
      index++;
    }
    if (count < DTAPI_FILE_LIST_PAGE) break;
  }
  dtapi_file_ack(request_sequence, index);
}

static DTAPI_FILE_CODE void dtapi_file_handle_stat(const dtapi_file_frame_t *request) {
  char path[DTAPI_FILE_PATH_MAX + 1U];
  FILINFO info;
  if (request->offset != 0U) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ARGUMENT);
    return;
  }
  if (!dtapi_file_path(request->payload, request->payload_length, path, false)) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_PATH);
    return;
  }
  FRESULT result = sd_manager_stat(path, &info);
  if (result != FR_OK) {
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  if (info.fsize > UINT32_MAX) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_TOO_LARGE);
    return;
  }
  response_frame.operation = DTAPI_FILE_OP_ACK;
  response_frame.sequence = request->sequence;
  response_frame.offset = 0U;
  response_frame.payload_length = 5U;
  response_frame.payload[0] = info.fattrib;
  uint32_t size = (uint32_t)info.fsize;
  response_frame.payload[1] = (uint8_t)size;
  response_frame.payload[2] = (uint8_t)(size >> 8);
  response_frame.payload[3] = (uint8_t)(size >> 16);
  response_frame.payload[4] = (uint8_t)(size >> 24);
  dtapi_file_send();
}

static DTAPI_FILE_CODE void dtapi_file_handle_get(const dtapi_file_frame_t *request) {
  uint16_t request_sequence = request->sequence;
  uint32_t request_offset = request->offset;
  char path[DTAPI_FILE_PATH_MAX + 1U];
  FILINFO info;
  if (!dtapi_file_path(request->payload, request->payload_length, path, false)) {
    dtapi_file_nak(request_sequence, request_offset, DTAPI_FILE_ERR_PATH);
    return;
  }
  FRESULT result = sd_manager_stat(path, &info);
  if (result != FR_OK) {
    dtapi_file_nak(request_sequence, request_offset, dtapi_file_map_result(result));
    return;
  }
  if (info.fattrib & AM_DIR) {
    dtapi_file_nak(request_sequence, request_offset, DTAPI_FILE_ERR_IS_DIRECTORY);
    return;
  }
  if (info.fsize > UINT32_MAX || request_offset > info.fsize) {
    dtapi_file_nak(request_sequence, request_offset, DTAPI_FILE_ERR_SIZE);
    return;
  }
  dtapi_file_reply(DTAPI_FILE_OP_ACK, request_sequence, (uint32_t)info.fsize, DTAPI_FILE_ERR_OK);
  uint32_t offset = request_offset;
  uint16_t sequence = (uint16_t)(request_sequence + 1U);
  while (offset < (uint32_t)info.fsize) {
    UINT read = 0;
    FSIZE_t file_size = 0;
    response_frame.operation = DTAPI_FILE_OP_DATA;
    response_frame.sequence = sequence;
    response_frame.offset = offset;
    response_frame.payload_length = DTAPI_FILE_MAX_PAYLOAD;
    result = sd_manager_read(path, offset, response_frame.payload, DTAPI_FILE_MAX_PAYLOAD,
                             &read, &file_size);
    if (result != FR_OK || !read || file_size != info.fsize) {
      dtapi_file_nak(sequence, offset,
                     result == FR_OK ? DTAPI_FILE_ERR_IO : dtapi_file_map_result(result));
      return;
    }
    response_frame.payload_length = (uint16_t)read;
    if (!dtapi_file_wait_data_ack(&response_frame)) return;
    offset += read;
    sequence++;
  }
  dtapi_file_ack(sequence, offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle_put_begin(const dtapi_file_frame_t *request) {
  if (upload_active) {
    size_t target_length = strlen(dtapi_file_upload_target());
    if (request->sequence == 0U && request->payload_length == target_length + 1U &&
        request->payload[0] == (uint8_t)upload_overwrite &&
        request->offset == put_state.expected_size &&
        memcmp(request->payload + 1U, dtapi_file_upload_target(), target_length) == 0) {
      dtapi_file_ack(request->sequence, request->offset);
      return;
    }
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_BUSY);
    return;
  }
  if (request->sequence != 0U || request->payload_length < 2U || request->payload[0] > 1U) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ARGUMENT);
    return;
  }
  char target[DTAPI_FILE_PATH_MAX + 1U];
  if (!dtapi_file_path(request->payload + 1U, request->payload_length - 1U, target, false)) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_PATH);
    return;
  }
  FILINFO info;
  FRESULT target_result = sd_manager_stat(target, &info);
  bool exists = target_result == FR_OK;
  if (exists && (info.fattrib & AM_DIR)) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_IS_DIRECTORY);
    return;
  }
  if (!exists && target_result != FR_NO_FILE) {
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(target_result));
    return;
  }
  upload_overwrite = request->payload[0] == 1U;
  if (exists && !upload_overwrite) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_EXISTS);
    return;
  }
  FRESULT result = dtapi_file_choose_temp(upload_stage, upload_backup);
  if (result != FR_OK) {
    dtapi_file_reset_upload();
    dtapi_file_nak(request->sequence, request->offset,
                   result == FR_EXIST ? DTAPI_FILE_ERR_BUSY : dtapi_file_map_result(result));
    return;
  }
  memcpy(dtapi_file_upload_target(), target, strlen(target) + 1U);
  result = sd_manager_write(upload_stage, NULL, 0U, false);
  if (result != FR_OK) {
    dtapi_file_reset_upload();
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  dtapi_file_put_state_init(&put_state, request->offset, request->sequence);
  completed_upload = false;
  upload_active = true;
  dtapi_file_ack(request->sequence, request->offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle_put_data(const dtapi_file_frame_t *request) {
  if (!upload_active) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_STATE);
    return;
  }
  dtapi_file_block_status_t status = dtapi_file_put_check(&put_state, request);
  if (status == DTAPI_FILE_BLOCK_DUPLICATE) {
    UINT read = 0;
    FSIZE_t file_size = 0;
    uint8_t stored_block[DTAPI_FILE_MAX_PAYLOAD];
    FRESULT result = sd_manager_read(upload_stage, request->offset, stored_block,
                                     request->payload_length, &read, &file_size);
    if (result == FR_OK && read == request->payload_length &&
        dtapi_file_put_data_matches(request, stored_block, (uint16_t)read))
      dtapi_file_ack(request->sequence, request->offset);
    else {
      dtapi_file_abort_upload();
      dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ORDER);
    }
    return;
  }
  if (status != DTAPI_FILE_BLOCK_ACCEPT) {
    dtapi_file_error_t error = status == DTAPI_FILE_BLOCK_SIZE_ERROR ? DTAPI_FILE_ERR_SIZE :
                                                                    DTAPI_FILE_ERR_ORDER;
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, error);
    return;
  }
  FRESULT result = sd_manager_write(upload_stage, request->payload, request->payload_length, true);
  if (result != FR_OK) {
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  dtapi_file_put_commit(&put_state, request);
  dtapi_file_ack(request->sequence, request->offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle_put_end(const dtapi_file_frame_t *request) {
  if (request->payload_length != 0U) {
    if (upload_active) dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ARGUMENT);
    return;
  }
  if (!upload_active) {
    if (completed_upload && request->payload_length == 0U &&
        request->sequence == completed_sequence && request->offset == completed_size) {
      dtapi_file_ack(request->sequence, request->offset);
      return;
    }
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_STATE);
    return;
  }
  if (request->sequence != put_state.expected_sequence) {
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ORDER);
    return;
  }
  if (request->offset != put_state.expected_size || put_state.written != put_state.expected_size) {
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_SIZE);
    return;
  }
  FILINFO info;
  FRESULT result = sd_manager_stat(upload_stage, &info);
  if (result != FR_OK || (info.fattrib & AM_DIR) || info.fsize != put_state.expected_size) {
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset,
                   result == FR_OK ? DTAPI_FILE_ERR_SIZE : dtapi_file_map_result(result));
    return;
  }
  result = sd_manager_stat(dtapi_file_upload_target(), &info);
  bool target_exists = result == FR_OK;
  if (!target_exists && result != FR_NO_FILE) {
    dtapi_file_abort_upload();
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  if (target_exists) {
    if (!upload_overwrite || (info.fattrib & AM_DIR)) {
      dtapi_file_abort_upload();
      dtapi_file_nak(request->sequence, request->offset,
                     upload_overwrite ? DTAPI_FILE_ERR_PATH : DTAPI_FILE_ERR_EXISTS);
      return;
    }
    result = sd_manager_rename(dtapi_file_upload_target(), upload_backup);
    if (result != FR_OK) {
      dtapi_file_abort_upload();
      dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
      return;
    }
    result = sd_manager_rename(upload_stage, dtapi_file_upload_target());
    if (result != FR_OK) {
      FRESULT restore = sd_manager_rename(upload_backup, dtapi_file_upload_target());
      if (restore == FR_OK) dtapi_file_abort_upload();
      dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_IO);
      return;
    }
    (void)sd_manager_delete(upload_backup);
  } else {
    result = sd_manager_rename(upload_stage, dtapi_file_upload_target());
    if (result != FR_OK) {
      dtapi_file_abort_upload();
      dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
      return;
    }
  }
  completed_sequence = request->sequence;
  completed_size = request->offset;
  completed_upload = true;
  dtapi_file_reset_upload();
  dtapi_file_ack(request->sequence, request->offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle_delete(const dtapi_file_frame_t *request) {
  dtapi_file_error_t request_error =
      dtapi_file_path_request_error(request, DTAPI_FILE_OP_DELETE);
  if (request_error != DTAPI_FILE_ERR_OK) {
    dtapi_file_nak(request->sequence, request->offset, request_error);
    return;
  }
  char path[DTAPI_FILE_PATH_MAX + 1U];
  if (!dtapi_file_path(request->payload, request->payload_length, path, false)) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_PATH);
    return;
  }
  FILINFO info;
  FRESULT result = sd_manager_stat(path, &info);
  if (result != FR_OK) {
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  if (info.fattrib & AM_DIR) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_IS_DIRECTORY);
    return;
  }
  result = sd_manager_delete(path);
  if (result != FR_OK) {
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  dtapi_file_ack(request->sequence, request->offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle_mkdir(const dtapi_file_frame_t *request) {
  dtapi_file_error_t request_error =
      dtapi_file_path_request_error(request, DTAPI_FILE_OP_MKDIR);
  if (request_error != DTAPI_FILE_ERR_OK) {
    dtapi_file_nak(request->sequence, request->offset, request_error);
    return;
  }
  char path[DTAPI_FILE_PATH_MAX + 1U];
  if (!dtapi_file_path(request->payload, request->payload_length, path, false)) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_PATH);
    return;
  }
  FRESULT result = sd_manager_mkdir(path);
  if (result != FR_OK) {
    dtapi_file_nak(request->sequence, request->offset, dtapi_file_map_result(result));
    return;
  }
  dtapi_file_ack(request->sequence, request->offset);
}

static DTAPI_FILE_CODE void dtapi_file_handle(const dtapi_file_frame_t *request) {
  if (upload_active && request->operation != DTAPI_FILE_OP_PUT_DATA &&
      request->operation != DTAPI_FILE_OP_PUT_BEGIN && request->operation != DTAPI_FILE_OP_PUT_END &&
      request->operation != DTAPI_FILE_OP_ABORT) {
    dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_BUSY);
    return;
  }
  switch (request->operation) {
    case DTAPI_FILE_OP_LIST:
      dtapi_file_handle_list(request);
      break;
    case DTAPI_FILE_OP_STAT:
      dtapi_file_handle_stat(request);
      break;
    case DTAPI_FILE_OP_GET:
      dtapi_file_handle_get(request);
      break;
    case DTAPI_FILE_OP_PUT_BEGIN:
      dtapi_file_handle_put_begin(request);
      break;
    case DTAPI_FILE_OP_PUT_DATA:
      dtapi_file_handle_put_data(request);
      break;
    case DTAPI_FILE_OP_PUT_END:
      dtapi_file_handle_put_end(request);
      break;
    case DTAPI_FILE_OP_ABORT:
      if (request->payload_length != 0U) {
        dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ARGUMENT);
        break;
      }
      dtapi_file_abort_upload();
      dtapi_file_ack(request->sequence, request->offset);
      upload_active = false;
      return;
    case DTAPI_FILE_OP_DELETE:
      dtapi_file_handle_delete(request);
      break;
    case DTAPI_FILE_OP_MKDIR:
      dtapi_file_handle_mkdir(request);
      break;
    default:
      dtapi_file_nak(request->sequence, request->offset, DTAPI_FILE_ERR_ARGUMENT);
      break;
  }
}

void DTAPI_FILE_CODE dtapi_file_run(void) {
  sd_manager_init(fs_volume, fs_file);
  dtapi_file_reset_upload();
  completed_upload = false;
  dtapi_file_ack(0U, 0U);
  for (;;) {
    dtapi_file_rx_status_t status = dtapi_file_receive(&request_frame, DTAPI_FILE_SESSION_TIMEOUT_MS);
    if (status == DTAPI_FILE_RX_TIMEOUT) {
      dtapi_file_abort_upload();
      dtapi_file_nak(0U, 0U, DTAPI_FILE_ERR_TIMEOUT);
      return;
    }
    if (status == DTAPI_FILE_RX_CRC) {
      dtapi_file_nak(0U, 0U, DTAPI_FILE_ERR_CRC);
      continue;
    }
    if (status != DTAPI_FILE_RX_OK) {
      dtapi_file_nak(0U, 0U, status == DTAPI_FILE_RX_TOO_LARGE ?
                     DTAPI_FILE_ERR_TOO_LARGE : DTAPI_FILE_ERR_ARGUMENT);
      continue;
    }
    dtapi_file_handle(&request_frame);
    if (request_frame.operation == DTAPI_FILE_OP_ABORT && request_frame.payload_length == 0U)
      return;
  }
}