#ifndef DTAPI_H
#define DTAPI_H

#include <stdbool.h>
#include <stdint.h>

#define DTAPI_PARTB_CODE __attribute__((section(".text.dtapi_partb"), noinline))

void dtapi_command(int argc, char *argv[]);
void dtapi_tune_measure(uint32_t frequency, int *slot, float *swr, float *r, float *x);
#if defined(DTAPI) && defined(SD_ASSETS)
void shell_write(const void *buf, uint32_t size);
int shell_read(void *buf, uint32_t size);
void dtapi_file_run(void);
#endif

bool dtapi_command_status(int argc, char *argv[]);
bool dtapi_command_caps(int argc, char *argv[]);
bool dtapi_command_config(int argc, char *argv[]);
bool dtapi_command_scan(int argc, char *argv[]);
bool dtapi_command_tune(int argc, char *argv[]);
bool dtapi_command_select(int argc, char *argv[]);
bool dtapi_command_cal(int argc, char *argv[]);
bool dtapi_command_cable(int argc, char *argv[]);
bool dtapi_command_coax(int argc, char *argv[]);
bool dtapi_command_results(int argc, char *argv[]);

#endif