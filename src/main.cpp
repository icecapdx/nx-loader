#include <cstdio>
#include <string>

#include "usb/usb.h"
#include "transfer/transfer.h"
#include "rcm/rcm.h"

static int cmd_connect() {
    if (check_connected()) {
        printf("Nintendo Switch detected on USB\n");
        NxUsb usb;
        if (usb.open()) {
            printf("Successfully connected\n");
            return 0;
        }
        return 1;
    }
    printf("Nintendo Switch not found on USB\n");
    return 1;
}

static void usage() {
    printf("usage:\n");
    printf("  nx-loader connect                   check connection\n");
    printf("  nx-loader send <file or folder>     send nsp/nsz/xci/xcz to switch\n");
    printf("  nx-loader rcm <payload.bin>         inject RCM payload\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        usage();
        return 1;
    }

    std::string cmd = argv[1];

    if (cmd == "connect")
        return cmd_connect();

    if (cmd == "send") {
        if (argc < 3) {
            fprintf(stderr, "missing file path\n");
            usage();
            return 1;
        }
        return send_files(argv[2]);
    }

    if (cmd == "rcm") {
        if (argc < 3) {
            fprintf(stderr, "missing payload path\n");
            usage();
            return 1;
        }
        return rcm_inject(argv[2]);
    }

    usage();
    return 1;
}