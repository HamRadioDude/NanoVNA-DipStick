#include "captive_dns.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static size_t make_query(uint8_t *query, size_t capacity, const char *name,
                         uint16_t type)
{
  assert(capacity >= 12);
  memset(query, 0, capacity);
  query[0] = 0x12;
  query[1] = 0x34;
  query[2] = 0x01;
  query[5] = 0x01;

  size_t offset = 12;
  const char *label = name;
  while (*label != '\0') {
    const char *separator = strchr(label, '.');
    size_t length = separator == NULL ? strlen(label) : (size_t)(separator - label);
    assert(length > 0 && length <= 63 && offset + length + 1 < capacity);
    query[offset++] = (uint8_t)length;
    memcpy(query + offset, label, length);
    offset += length;
    if (separator == NULL)
      break;
    label = separator + 1;
  }
  query[offset++] = 0;
  query[offset++] = (uint8_t)(type >> 8);
  query[offset++] = (uint8_t)type;
  query[offset++] = 0;
  query[offset++] = 1;
  return offset;
}

static uint16_t read_u16(const uint8_t *bytes)
{
  return (uint16_t)((uint16_t)bytes[0] << 8 | bytes[1]);
}

int main(void)
{
  const uint8_t portal_ip[] = {192, 168, 4, 1};
  uint8_t query[256];
  uint8_t response[256];
  size_t query_length = make_query(query, sizeof(query),
                                   "connectivitycheck.android.com", 1);
  size_t response_length = captive_dns_build_response(
      query, query_length, response, sizeof(response), portal_ip);
  assert(response_length == query_length + 16);
  assert(response[0] == 0x12 && response[1] == 0x34);
  assert(read_u16(response + 2) == 0x8500);
  assert(read_u16(response + 4) == 1 && read_u16(response + 6) == 1);
  assert(response[query_length] == 0xc0 && response[query_length + 1] == 0x0c);
  assert(read_u16(response + query_length + 2) == 1);
  assert(read_u16(response + query_length + 4) == 1);
  assert(read_u16(response + query_length + 10) == 4);
  assert(memcmp(response + query_length + 12, portal_ip, sizeof(portal_ip)) == 0);

  query_length = make_query(query, sizeof(query), "portal.example", 28);
  response_length = captive_dns_build_response(
      query, query_length, response, sizeof(response), portal_ip);
  assert(response_length == query_length);
  assert(read_u16(response + 2) == 0x8500);
  assert(read_u16(response + 6) == 0);

  query_length = make_query(query, sizeof(query), "short.example", 1);
  assert(captive_dns_build_response(query, query_length, response,
                                    query_length + 15, portal_ip) == 0);
  assert(captive_dns_build_response(query, query_length - 1, response,
                                    sizeof(response), portal_ip) == 0);

  query[12] = 0xc0;
  query[13] = 0x0c;
  assert(captive_dns_build_response(query, query_length, response,
                                    sizeof(response), portal_ip) == 0);

  query_length = make_query(query, sizeof(query), "bad.example", 1);
  query[2] |= 0x80;
  assert(captive_dns_build_response(query, query_length, response,
                                    sizeof(response), portal_ip) == 0);

  query_length = make_query(query, sizeof(query), "bad.example", 1);
  query[5] = 2;
  assert(captive_dns_build_response(query, query_length, response,
                                    sizeof(response), portal_ip) == 0);

  puts("Captive DNS responder tests passed");
  return 0;
}