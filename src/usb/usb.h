#pragma once

#include <cstdint>
#include <cstdio>
#include <vector>
#include <libusb-1.0/libusb.h>

#define NS_VID 0x057E
#define NS_PID 0x3000
#define NS_INTERFACE 0
#define NS_CONFIGURATION 1

#define EP_IN 0x81
#define EP_OUT 0x01

#define WRITE_TIMEOUT 5050
#define READ_TIMEOUT 1000

struct NxUsb {
    libusb_context *ctx = nullptr;
    libusb_device_handle *handle = nullptr;

    ~NxUsb();
    bool open();
    void close();
    bool write(const uint8_t *data, int len);
    bool write(std::vector<uint8_t> &data, int len);
    std::vector<uint8_t> read();
};

bool check_connected();