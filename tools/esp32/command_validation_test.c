#include "command_validation.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
  assert(dipstick_command_is_allowed("help"));
  assert(dipstick_command_is_allowed("info"));
  assert(dipstick_command_is_allowed("version"));
  assert(dipstick_command_is_allowed("frequencies"));
  assert(dipstick_command_is_allowed("freq 144000000"));
  assert(dipstick_command_is_allowed("scan 50000 100000000 201 7"));
  assert(dipstick_command_is_allowed("data"));
  assert(dipstick_command_is_allowed("data 1"));
  assert(dipstick_command_is_allowed("pause"));
  assert(dipstick_command_is_allowed("resume"));
  assert(dipstick_command_is_allowed("dtapi caps"));
  assert(dipstick_command_is_allowed("dtapi scan 14000000 14500000 201"));
  assert(dipstick_command_is_allowed("dtapi tune 14200000"));
  assert(dipstick_command_is_allowed("dtapi select 5 2 0"));
  assert(dipstick_command_is_allowed("dtapi cal begin 3"));
  assert(dipstick_command_is_allowed("dtapi cal open"));
  assert(dipstick_command_is_allowed("dtapi cable"));
  assert(dipstick_command_is_allowed("dtapi coax short"));
  assert(dipstick_command_is_allowed("dtapi results get 12"));

  assert(dipstick_command_timeout_ms("version", 60000) == 5000);
  assert(dipstick_command_timeout_ms("dtapi caps", 60000) == 5000);
  assert(dipstick_command_timeout_ms("help", 2000) == 2000);
  assert(dipstick_command_timeout_ms("frequencies", 3000) == 3000);
  assert(dipstick_command_timeout_ms("dtapi scan 14000000 14500000 201", 60000) == 60000);
  assert(dipstick_command_timeout_ms(NULL, 60000) == 60000);

  assert(!dipstick_command_is_allowed(NULL));
  assert(!dipstick_command_is_allowed(""));
  assert(!dipstick_command_is_allowed("reset"));
  assert(!dipstick_command_is_allowed("freq 144000000; reset"));
  assert(!dipstick_command_is_allowed("freq 144000000\rreset"));
  assert(!dipstick_command_is_allowed("freq 3000000001"));
  assert(!dipstick_command_is_allowed("scan 100000000 50000 201 7"));
  assert(!dipstick_command_is_allowed("scan 50000 100000000 202 7"));
  assert(!dipstick_command_is_allowed("scan 50000 100000000 201 0"));
  assert(!dipstick_command_is_allowed("data 2"));
  assert(!dipstick_command_is_allowed("dtapi scan 14500000 14000000 201"));
  assert(!dipstick_command_is_allowed("dtapi scan 14000000 14500000 202"));
  assert(!dipstick_command_is_allowed("dtapi tune 40000"));
  assert(!dipstick_command_is_allowed("dtapi select 32 2 0"));
  assert(!dipstick_command_is_allowed("dtapi select 5 0 0"));
  assert(!dipstick_command_is_allowed("dtapi cal begin 4"));
  assert(!dipstick_command_is_allowed("dtapi coax arbitrary"));
  assert(!dipstick_command_is_allowed("dtapi results delete 0"));
  assert(!dipstick_command_is_allowed("dtapi results compare 12"));

  puts("command validation: PASS");
  return 0;
}
