#include "dtapi.h"

#include <string.h>

int shell_printf(const char *fmt, ...);

void dtapi_command(int argc, char *argv[]) {
  if (argc > 0) {
    if (strcmp(argv[0], "status") == 0) {
      dtapi_command_status(argc, argv);
      return;
    }
#ifdef SD_ASSETS
    if (strcmp(argv[0], "file") == 0) {
      if (argc == 1) dtapi_file_run();
      else shell_printf("DTAPI/1 ERR ARG\r\n");
      return;
    }
#endif
    if (strcmp(argv[0], "caps") == 0 && dtapi_command_caps(argc, argv)) return;
    if (strcmp(argv[0], "config") == 0 && dtapi_command_config(argc, argv)) return;
    if ((strcmp(argv[0], "scan") == 0 || strcmp(argv[0], "chart") == 0 ||
         strcmp(argv[0], "filter") == 0 || strcmp(argv[0], "choke") == 0) &&
        dtapi_command_scan(argc, argv)) return;
    if (strcmp(argv[0], "tune") == 0 && dtapi_command_tune(argc, argv)) return;
    if (strcmp(argv[0], "select") == 0 && dtapi_command_select(argc, argv)) return;
    if (strcmp(argv[0], "cal") == 0 && dtapi_command_cal(argc, argv)) return;
    if (strcmp(argv[0], "cable") == 0 && dtapi_command_cable(argc, argv)) return;
    if (strcmp(argv[0], "coax") == 0 && dtapi_command_coax(argc, argv)) return;
    if (strcmp(argv[0], "results") == 0 && dtapi_command_results(argc, argv)) return;
  }
  shell_printf("DTAPI/1 ERR ARG\r\n");
}