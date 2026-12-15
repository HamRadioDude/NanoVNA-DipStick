#include "wifi_config.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  int connect_error;
  int store_error;
  unsigned connect_calls;
  unsigned store_calls;
  bool ap_available;
  bool stored_new_credentials;
  char connected_ssid[33];
  char saved_ssid[33];
} mock_wifi_t;

typedef struct {
  bool ssid_present;
  bool password_present;
  unsigned erase_calls;
  unsigned commit_calls;
} mock_store_t;

static int mock_connect(void *context, const char *ssid, const char *password)
{
  mock_wifi_t *mock = context;
  mock->connect_calls++;
  assert(strcmp(password, "test-pass") == 0);
  if (mock->connect_error != 0) {
    mock->ap_available = true;
    return mock->connect_error;
  }
  mock->ap_available = true;
  snprintf(mock->connected_ssid, sizeof(mock->connected_ssid), "%s", ssid);
  return 0;
}

static int mock_store(void *context, const char *ssid, const char *password)
{
  mock_wifi_t *mock = context;
  mock->store_calls++;
  assert(mock->ap_available);
  assert(strcmp(mock->connected_ssid, ssid) == 0);
  assert(strcmp(password, "test-pass") == 0);
  if (mock->store_error != 0)
    return mock->store_error;
  mock->stored_new_credentials = true;
  snprintf(mock->saved_ssid, sizeof(mock->saved_ssid), "%s", ssid);
  return 0;
}

static int mock_erase(void *context, const char *key)
{
  mock_store_t *store = context;
  store->erase_calls++;
  if (strcmp(key, "ssid") == 0) {
    if (!store->ssid_present) return -2;
    store->ssid_present = false;
    return 0;
  }
  assert(strcmp(key, "password") == 0);
  if (!store->password_present) return -2;
  store->password_present = false;
  return 0;
}

static int mock_commit(void *context)
{
  mock_store_t *store = context;
  store->commit_calls++;
  return 0;
}

int main(void)
{
  char max_ssid[33], too_long_ssid[34];
  char max_password[64], too_long_password[65];
  memset(max_ssid, 's', sizeof(max_ssid) - 1);
  max_ssid[sizeof(max_ssid) - 1] = '\0';
  memset(too_long_ssid, 's', sizeof(too_long_ssid) - 1);
  too_long_ssid[sizeof(too_long_ssid) - 1] = '\0';
  memset(max_password, 'p', sizeof(max_password) - 1);
  max_password[sizeof(max_password) - 1] = '\0';
  memset(too_long_password, 'p', sizeof(too_long_password) - 1);
  too_long_password[sizeof(too_long_password) - 1] = '\0';
  assert(wifi_credentials_valid("router", ""));
  assert(wifi_credentials_valid("router", "12345678"));
  assert(wifi_credentials_valid(max_ssid, max_password));
  assert(!wifi_credentials_valid("", "12345678"));
  assert(!wifi_credentials_valid(too_long_ssid, "12345678"));
  assert(!wifi_credentials_valid("router", "short"));
  assert(!wifi_credentials_valid("router", too_long_password));
  assert(!wifi_credentials_valid("bad\nssid", "12345678"));
  assert(!wifi_credentials_valid("router", "bad\npass"));
  assert(wifi_connect_retry_allowed(0, 3, false));
  assert(wifi_connect_retry_allowed(2, 3, false));
  assert(!wifi_connect_retry_allowed(3, 3, false));
  assert(!wifi_connect_retry_allowed(0, 3, true));

  mock_wifi_t mock = {.ap_available = true};
  int operation_error = 0;
  wifi_config_apply_result_t result = wifi_config_apply(
      "router", "test-pass", mock_connect, mock_store, &mock,
      &operation_error);
  assert(result == WIFI_CONFIG_APPLY_OK);
  assert(operation_error == 0);
  assert(mock.connect_calls == 1 && mock.store_calls == 1);
  assert(mock.stored_new_credentials && mock.ap_available);

  mock = (mock_wifi_t){.connect_error = 17, .ap_available = true};
  snprintf(mock.saved_ssid, sizeof(mock.saved_ssid), "%s", "old-router");
  result = wifi_config_apply("router", "test-pass", mock_connect,
                             mock_store, &mock, &operation_error);
  assert(result == WIFI_CONFIG_APPLY_CONNECT_FAILED);
  assert(operation_error == 17);
  assert(mock.connect_calls == 1 && mock.store_calls == 0);
  assert(!mock.stored_new_credentials && mock.ap_available);
  assert(strcmp(mock.saved_ssid, "old-router") == 0);

  mock = (mock_wifi_t){.store_error = 23, .ap_available = true};
  snprintf(mock.saved_ssid, sizeof(mock.saved_ssid), "%s", "old-router");
  result = wifi_config_apply("router", "test-pass", mock_connect,
                             mock_store, &mock, &operation_error);
  assert(result == WIFI_CONFIG_APPLY_STORE_FAILED);
  assert(operation_error == 23);
  assert(mock.connect_calls == 1 && mock.store_calls == 1);
  assert(!mock.stored_new_credentials && mock.ap_available);
  assert(strcmp(mock.saved_ssid, "old-router") == 0);

  mock = (mock_wifi_t){.ap_available = true};
  result = wifi_config_apply("router", "short", mock_connect, mock_store,
                             &mock, &operation_error);
  assert(result == WIFI_CONFIG_APPLY_INVALID);
  assert(operation_error == 0);
  assert(mock.connect_calls == 0 && mock.store_calls == 0);

  mock_store_t stored = {
      .ssid_present = true,
      .password_present = true,
  };
  assert(wifi_config_forget(mock_erase, mock_commit, &stored, -2) == 0);
  assert(!stored.ssid_present && !stored.password_present);
  assert(stored.erase_calls == 2 && stored.commit_calls == 1);

  puts("Wi-Fi configuration policy tests passed");
  return 0;
}