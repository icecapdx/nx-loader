#include "usb.h"

NxUsb::~NxUsb() { close(); }

bool NxUsb::open() {
    int r = libusb_init(&ctx);
    if (r < 0) {
        fprintf(stderr, "libusb init failed: %s\n", libusb_error_name(r));
        return false;
    }

    libusb_device **devs;
    ssize_t cnt = libusb_get_device_list(ctx, &devs);
    if (cnt < 0) {
        fprintf(stderr, "failed to get device list: %s\n", libusb_error_name((int)cnt));
        return false;
    }

    libusb_device *target = nullptr;
    for (ssize_t i = 0; i < cnt; i++) {
        libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(devs[i], &desc) == 0) {
            if (desc.idVendor == NS_VID && desc.idProduct == NS_PID) {
                target = devs[i];
                break;
            }
        }
    }

    if (!target) {
        fprintf(stderr, "Nintendo Switch not found on USB\n");
        libusb_free_device_list(devs, 1);
        return false;
    }

    int r2 = libusb_open(target, &handle);
    libusb_free_device_list(devs, 1);

    if (r2 != 0) {
        if (r2 == LIBUSB_ERROR_ACCESS)
            fprintf(stderr, "permission denied opening device — run as root or set udev rules\n");
        else
            fprintf(stderr, "failed to open device: %s\n", libusb_error_name(r2));
        handle = nullptr;
        return false;
    }

    libusb_set_auto_detach_kernel_driver(handle, 1);

    r2 = libusb_set_configuration(handle, NS_CONFIGURATION);
    if (r2 != 0) {
        fprintf(stderr, "set configuration failed: %s\n", libusb_error_name(r2));
        return false;
    }

    r2 = libusb_claim_interface(handle, NS_INTERFACE);
    if (r2 != 0) {
        fprintf(stderr, "claim interface failed: %s\n", libusb_error_name(r2));
        return false;
    }

    libusb_clear_halt(handle, EP_IN);
    libusb_clear_halt(handle, EP_OUT);

    return true;
}

void NxUsb::close() {
    if (handle) {
        libusb_release_interface(handle, NS_INTERFACE);
        libusb_close(handle);
        handle = nullptr;
    }
    if (ctx) {
        libusb_exit(ctx);
        ctx = nullptr;
    }
}

bool NxUsb::write(const uint8_t *data, int len) {
    std::vector<uint8_t> buf(data, data + len);
    int transferred = 0;
    while (true) {
        int r = libusb_bulk_transfer(handle, EP_OUT,
            buf.data(), len, &transferred, WRITE_TIMEOUT);
        if (r == 0) {
            if (transferred == len)
                return true;
            fprintf(stderr, "write mismatch: expected %d, got %d\n", len, transferred);
            return false;
        }
        if (r == LIBUSB_ERROR_TIMEOUT)
            continue;
        if (r == LIBUSB_ERROR_PIPE) {
            libusb_clear_halt(handle, EP_OUT);
            fprintf(stderr, "write failed: endpoint stalled (PIPE), cleared halt and retrying\n");
            continue;
        }
        fprintf(stderr, "write failed: %s\n", libusb_error_name(r));
        return false;
    }
}

bool NxUsb::write(std::vector<uint8_t> &data, int len) {
    int transferred = 0;
    while (true) {
        int r = libusb_bulk_transfer(handle, EP_OUT,
            data.data(), len, &transferred, WRITE_TIMEOUT);
        if (r == 0) {
            if (transferred == len)
                return true;
            fprintf(stderr, "write mismatch: expected %d, got %d\n", len, transferred);
            return false;
        }
        if (r == LIBUSB_ERROR_TIMEOUT)
            continue;
        if (r == LIBUSB_ERROR_PIPE) {
            libusb_clear_halt(handle, EP_OUT);
            continue;
        }
        fprintf(stderr, "write failed: %s\n", libusb_error_name(r));
        return false;
    }
}

std::vector<uint8_t> NxUsb::read() {
    std::vector<uint8_t> buf(512);
    int transferred = 0;
    while (true) {
        int r = libusb_bulk_transfer(handle, EP_IN,
            buf.data(), (int)buf.size(), &transferred, READ_TIMEOUT);
        if (r == 0) {
            buf.resize(transferred);
            return buf;
        }
        if (r == LIBUSB_ERROR_TIMEOUT)
            continue;
        if (r == LIBUSB_ERROR_PIPE) {
            libusb_clear_halt(handle, EP_IN);
            continue;
        }
        fprintf(stderr, "read failed: %s\n", libusb_error_name(r));
        return {};
    }
}

bool check_connected() {
    libusb_context *ctx = nullptr;
    if (libusb_init(&ctx) < 0) {
        fprintf(stderr, "libusb init failed\n");
        return false;
    }

    libusb_device **devs;
    ssize_t cnt = libusb_get_device_list(ctx, &devs);
    if (cnt < 0) {
        libusb_exit(ctx);
        return false;
    }

    bool found = false;
    for (ssize_t i = 0; i < cnt; i++) {
        libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(devs[i], &desc) == 0) {
            if (desc.idVendor == NS_VID && desc.idProduct == NS_PID) {
                found = true;
                break;
            }
        }
    }

    libusb_free_device_list(devs, 1);
    libusb_exit(ctx);
    return found;
}