#include "dipstick_service.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int transport_error;
  uint32_t expected_timeout_ms;
  bool no_live_result;
  bool invalid_coax_short;
  bool mismatched_result_sequence;
  unsigned calls;
  char last_command[64];
} mock_uart_t;

static const char caps_response[] =
  "dtapi caps\r\n"
  "DTAPI/1 CAPS\r\n"
  "S,5,2,0,14200000,1,256,14000000,14500000\r\n"
  "F,scan,tune,calibration,cable,coax,results\r\n"
  "B,0,50000,100000,0,Test Band\r\n"
  "B,5,14000000,14500000,1,20m\r\n"
  "M,0,Band\r\nM,1,CW\r\n"
  "R,1,R1\r\nR,2,R2\r\nR,3,R3\r\n"
  "END\r\n";

static const char scan_response[] =
  "DTAPI/1 SCAN\r\n"
  "S,2,1,1,1,14000000,14500000\r\n"
  "A,1,150,14200000,14000000,14400000,500,125\r\n"
  "P,0,14000000,180,5000,-100,490,20\r\n"
  "P,1,14500000,190,5100,-120,510,-10\r\n"
  "END\r\n";

static void set_response(char *response, size_t size, const char *text)
{
  int length = snprintf(response, size, "%s", text);
  assert(length >= 0 && (size_t)length < size);
}

static int mock_transport(void *context, const char *command, char *response,
                          size_t response_size, uint32_t timeout_ms)
{
  mock_uart_t *mock = context;
  assert(timeout_ms == mock->expected_timeout_ms);
  mock->calls++;
  snprintf(mock->last_command, sizeof(mock->last_command), "%s", command);
  if (mock->transport_error != 0)
    return mock->transport_error;
  if (strcmp(command, "dtapi caps") == 0) {
    set_response(response, response_size, caps_response);
  } else if (strcmp(command, "dtapi select 5 2 0") == 0) {
    set_response(response, response_size,
      "dtapi select 5 2 0\r\nDTAPI/1 SELECT\r\nS,5,2,0,14200000,1\r\nEND\r\n");
  } else if (strcmp(command, "dtapi scan 14000000 14500000 2") == 0) {
    set_response(response, response_size, scan_response);
  } else if (strcmp(command, "dtapi tune 14200000") == 0) {
    set_response(response, response_size,
      "dtapi tune 14200000\r\nDTAPI/1 TUNE\r\nT,14200000,1,1,150,500,125\r\nEND\r\n");
  } else if (strcmp(command, "dtapi cal open") == 0) {
    set_response(response, response_size, "DTAPI/1 ERR STATE\r\n");
  } else if (strncmp(command, "dtapi cal ", 10) == 0) {
    set_response(response, response_size,
      "DTAPI/1 CAL\r\nS,256,0,0,0,0,1,1500000,31000000\r\nEND\r\n");
  } else if (strcmp(command, "dtapi cable") == 0) {
    set_response(response, response_size,
      "DTAPI/1 CABLE\r\nC,1,123,14000000,14500000,25,30\r\n"
      "L,1850000,-1\r\nL,3650000,1\r\nL,7150000,2\r\n"
      "L,14175000,3\r\nL,21225000,4\r\nL,28500000,5\r\n"
      "L,50300000,6\r\nL,146000000,7\r\nL,223500000,8\r\n"
      "L,440000000,9\r\nL,868000000,10\r\nL,915000000,11\r\nEND\r\n");
  } else if (strcmp(command, "dtapi coax open") == 0) {
    set_response(response, response_size,
      "DTAPI/1 COAX\r\nX,0,1,123,14000000,14500000,25,30\r\nEND\r\n");
  } else if (strcmp(command, "dtapi coax short") == 0) {
    set_response(response, response_size, mock->invalid_coax_short ?
      "DTAPI/1 COAX\r\nX,-2147483647,0,0,0,0\r\nEND\r\n" :
      "DTAPI/1 COAX\r\nX,5000,1,123,14000000,14500000\r\nEND\r\n");
  } else if (strcmp(command, "dtapi results list") == 0) {
    set_response(response, response_size,
      "dtapi results list\r\nDTAPI/1 RESULTS\r\nS,0,7,5,150,14200000,14000000,14500000,2\r\nEND\r\n");
  } else if (strncmp(command, "dtapi results get ", 18) == 0) {
    unsigned sequence = (unsigned)strtoul(command + 18, NULL, 10);
    char text[256];
    if (mock->mismatched_result_sequence) sequence++;
    snprintf(text, sizeof(text),
      "DTAPI/1 RESULTS\r\nS,0,%u,5,150,14200000,14000000,14500000,2\r\n"
      "C,0,150\r\nC,1,175\r\nEND\r\n", sequence);
    set_response(response, response_size, text);
  } else if (strcmp(command, "dtapi results save") == 0) {
    set_response(response, response_size, mock->no_live_result ?
      "DTAPI/1 ERR NO_RESULT\r\n" :
      "DTAPI/1 RESULTS\r\nSAVED,0,8\r\nEND\r\n");
  } else if (strcmp(command, "dtapi results delete 7") == 0) {
    set_response(response, response_size,
      "DTAPI/1 RESULTS\r\nDELETED,7\r\nEND\r\n");
  } else {
    return DIPSTICK_ERR_PROTOCOL;
  }
  return DIPSTICK_OK;
}

int main(void)
{
  mock_uart_t mock = {.expected_timeout_ms = 1234};
  dipstick_service_init(mock_transport, &mock, 1234);

  dipstick_capabilities_t *caps = malloc(sizeof(*caps));
  assert(caps != NULL);
  assert(dipstick_service_parse_capabilities(caps_response, caps) == DIPSTICK_OK);
  assert(caps->band_count == 2 && caps->mode_count == 2 && caps->region_count == 3);
  assert(caps->features == DIPSTICK_FEATURE_ALL);
  assert(caps->band_id == 5 && caps->calibration_state == 1 && caps->bands[1].low_hz == 14000000);
  assert(dipstick_service_capabilities(caps) == DIPSTICK_OK);
  assert(strcmp(mock.last_command, "dtapi caps") == 0 && caps->features == DIPSTICK_FEATURE_ALL);
  mock.expected_timeout_ms = 5000;
  assert(dipstick_service_capabilities_timeout(caps, 5000) == DIPSTICK_OK);
  assert(strcmp(mock.last_command, "dtapi caps") == 0);
  mock.expected_timeout_ms = 1234;
  assert(dipstick_service_parse_capabilities(
    "DTAPI/1 CAPS\r\nS,5,2,0,14200000,1,256,14000000,14500000\r\n"
    "F,scan,future_feature\r\nB,5,14000000,14500000,1,20m\r\n"
    "M,0,Band\r\nR,1,R1\r\nR,2,R2\r\nR,3,R3\r\nEND\r\n", caps) == DIPSTICK_OK);
  assert(caps->features == DIPSTICK_FEATURE_SCAN);
  assert(dipstick_service_parse_capabilities(
    "DTAPI/1 CAPS\r\nS,5,2,0,14200000,1,256,14000000,14500000\r\n"
    "B,5,14000000,14500000,1,20m\r\nM,0,Band\r\n"
    "R,1,R1\r\nR,2,R2\r\nR,3,R3\r\nEND\r\n", caps) == DIPSTICK_OK);
  assert(caps->features == DIPSTICK_FEATURE_ALL);
  assert(dipstick_service_parse_capabilities(
    "DTAPI/1 CAPS\r\nS,5,2,0,14200000,1,256,14000000,14500000\r\n"
    "F,scan,scan\r\nB,5,14000000,14500000,1,20m\r\n"
    "M,0,Band\r\nR,1,R1\r\nR,2,R2\r\nR,3,R3\r\nEND\r\n", caps) == DIPSTICK_ERR_PROTOCOL);
  assert(dipstick_service_parse_capabilities("DTAPI/1 CAPS\r\nEND\r\n", caps) == DIPSTICK_ERR_PROTOCOL);
  assert(dipstick_service_parse_capabilities(
    "DTAPI/1 CAPS\r\nS,5,2,0,14200000,9,256,14000000,14500000\r\nEND\r\n", caps) == DIPSTICK_ERR_PROTOCOL);

  dipstick_scan_result_t *scan = malloc(sizeof(*scan));
  assert(scan != NULL);
  assert(dipstick_service_parse_scan(scan_response, scan) == DIPSTICK_OK);
  assert(scan->point_count == 2 && scan->analysis.swr100 == 150 &&
         scan->points[1].frequency_hz == 14500000 && scan->points[1].reactance_tenths == -10);
  assert(dipstick_service_parse_scan(
    "DTAPI/1 SCAN\r\nS,2,1,1,1,14000000,14500000\r\n"
    "A,1,150,14200000,14000000,14400000,500,125\r\n"
    "P,0,14000000,180,5000,-100,490,20\r\nEND\r\n", scan) == DIPSTICK_ERR_PROTOCOL);
  assert(dipstick_service_parse_scan(
    "DTAPI/1 SCAN\r\nS,2,1,1,1,14000000,14500000\r\n"
    "A,1,150,14200000,14000000,14400000,500,125\r\n"
    "P,0,14000000,180,5000,-100,490,20\r\n"
    "P,1,14500000,190,5100,-120,510,-10\r\nEND\r\nEXTRA\r\n", scan) == DIPSTICK_ERR_PROTOCOL);
  assert(dipstick_service_parse_scan(
    "DTAPI/1 SCAN\r\nS,2,1,1,1,14000000,14500000\r\n"
    "A,1,150,14200000,14000000,14400000,500,125\r\n"
    "P,1,14000000,180,5000,-100,490,20\r\n"
    "P,1,14500000,190,5100,-120,510,-10\r\nEND\r\n", scan) == DIPSTICK_ERR_PROTOCOL);

  dipstick_scan_request_t request = {
    .band_id = 5, .region_id = 2, .mode_id = 0,
    .have_range = false, .points = 2,
  };
  assert(dipstick_service_scan(&request, scan) == DIPSTICK_OK);
  assert(strcmp(mock.last_command, "dtapi scan 14000000 14500000 2") == 0);
  unsigned calls = mock.calls;
  request.band_id = 31;
  assert(dipstick_service_scan(&request, scan) == DIPSTICK_ERR_INVALID && mock.calls == calls + 1);
  request.band_id = 5;
  request.points = 202;
  assert(dipstick_service_scan(&request, scan) == DIPSTICK_ERR_INVALID);
  request.points = 2;
  request.have_range = true;
  request.start_hz = 13000000;
  request.stop_hz = 14500000;
  assert(dipstick_service_scan(&request, scan) == DIPSTICK_ERR_INVALID);

  dipstick_tune_result_t tune;
  assert(dipstick_service_tune(14200000, &tune) == DIPSTICK_OK && tune.swr100 == 150);
  assert(dipstick_service_tune(1000, &tune) == DIPSTICK_ERR_INVALID);
  dipstick_calibration_t calibration;
  assert(dipstick_service_calibration("begin", 0, &calibration) == DIPSTICK_OK &&
         calibration.active && calibration.start_hz == 1500000);
  assert(dipstick_service_calibration("open", 0, &calibration) == DIPSTICK_ERR_INVALID);
  assert(dipstick_service_calibration("begin", 4, &calibration) == DIPSTICK_ERR_INVALID);
  assert(dipstick_service_calibration("shell", 0, &calibration) == DIPSTICK_ERR_INVALID);

  dipstick_cable_result_t cable;
  assert(dipstick_service_cable(&cable) == DIPSTICK_OK && cable.point_count == 12);
  assert(cable.points[0].loss_hundredths == -1 && cable.points[11].frequency_hz == 915000000);
  dipstick_coax_result_t coax;
  assert(dipstick_service_coax("open", &coax) == DIPSTICK_OK && coax.low_hz == 14000000);
  assert(dipstick_service_coax("short", &coax) == DIPSTICK_OK && coax.z0_hundredths == 5000);
  mock.invalid_coax_short = true;
  assert(dipstick_service_coax("short", &coax) == DIPSTICK_ERR_INVALID);
  mock.invalid_coax_short = false;
  assert(dipstick_service_coax("arbitrary", &coax) == DIPSTICK_ERR_INVALID);

  dipstick_results_t *results = malloc(sizeof(*results));
  assert(results != NULL);
  assert(dipstick_service_results("list", 0, 0, results) == DIPSTICK_OK &&
         results->count == 1 && results->items[0].sequence == 7 && !results->items[0].curve_loaded);
  assert(dipstick_service_results("get", 7, 0, results) == DIPSTICK_OK &&
         results->count == 1 && results->items[0].curve_count == 2 &&
         results->items[0].curve_loaded && results->items[0].curve[1] == 175);
  mock.mismatched_result_sequence = true;
  assert(dipstick_service_results("get", 7, 0, results) == DIPSTICK_ERR_PROTOCOL);
  mock.mismatched_result_sequence = false;
  assert(dipstick_service_results("compare", 7, 8, results) == DIPSTICK_OK && results->count == 2);
  assert(dipstick_service_results("compare", 7, 7, results) == DIPSTICK_ERR_INVALID);
  assert(dipstick_service_results("save", 0, 0, results) == DIPSTICK_OK && results->affected_sequence == 8);
  mock.no_live_result = true;
  assert(dipstick_service_results("save", 0, 0, results) == DIPSTICK_ERR_NO_RESULT);
  mock.no_live_result = false;
  assert(dipstick_service_results("delete", 7, 0, results) == DIPSTICK_OK && results->affected_sequence == 7);

  mock.transport_error = DIPSTICK_ERR_TIMEOUT;
  assert(dipstick_service_capabilities(caps) == DIPSTICK_ERR_TIMEOUT);
  mock.transport_error = DIPSTICK_ERR_OVERFLOW;
  assert(dipstick_service_capabilities(caps) == DIPSTICK_ERR_OVERFLOW);
  mock.transport_error = -99;
  assert(dipstick_service_capabilities(caps) == DIPSTICK_ERR_TRANSPORT);

  free(results);
  free(scan);
  free(caps);
  puts("DipStick service parser and contracts: PASS");
  return 0;
}