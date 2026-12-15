#include "captive_http_policy.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
  assert(captive_http_should_redirect(true, "/generate_204"));
  assert(captive_http_should_redirect(true, "/hotspot-detect.html"));
  assert(captive_http_should_redirect(true, "/connecttest.txt"));
  assert(captive_http_should_redirect(true, "/apiary"));
  assert(!captive_http_should_redirect(true, "/api/v1/status"));
  assert(!captive_http_should_redirect(true, "/api"));
  assert(!captive_http_should_redirect(true, "/api?probe=1"));
  assert(!captive_http_should_redirect(false, "/generate_204"));
  assert(!captive_http_should_redirect(true, NULL));
  puts("Captive HTTP routing policy tests passed");
  return 0;
}