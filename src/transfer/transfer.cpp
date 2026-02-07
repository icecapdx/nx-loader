#include "transfer.h"
#include "../usb/usb.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <vector>

#define CHUNK_SIZE 0x800000

static const uint8_t TUL0[] = { 'T', 'U', 'L', '0' };
static const uint8_t STANDARD_REPLY[] = {
    0x54, 0x55, 0x43, 0x30,
    0x01, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00
};
static const uint8_t ZERO_12[12] = {};
static const uint8_t PADDING[8] = {};

static void int_to_le32(uint8_t *out, uint32_t val) {
    out[0] = val & 0xFF;
    out[1] = (val >> 8) & 0xFF;
    out[2] = (val >> 16) & 0xFF;
    out[3] = (val >> 24) & 0xFF;
}

static uint64_t le64_to_uint(const uint8_t *data) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--)
        v = (v << 8) | data[i];
    return v;
}

static bool is_installable(const std::filesystem::path &p) {
    auto ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    return ext == ".nsp" || ext == ".nsz" || ext == ".xci" || ext == ".xcz";
}

std::map<std::string, std::filesystem::path> collect_files(const char *input) {
    namespace fs = std::filesystem;
    std::map<std::string, fs::path> files;
    fs::path path(input);

    if (!fs::exists(path)) {
        fprintf(stderr, "path not found: %s\n", input);
        return files;
    }

    if (fs::is_directory(path)) {
        for (auto &entry : fs::directory_iterator(path)) {
            if (entry.is_regular_file() && is_installable(entry.path()))
                files[entry.path().filename().string()] = entry.path();
        }
    } else if (fs::is_regular_file(path)) {
        files[path.filename().string()] = path;
    }

    return files;
}

int send_files(const char *input) {
    namespace fs = std::filesystem;

    auto files = collect_files(input);
    if (files.empty()) {
        fprintf(stderr, "no files found at: %s\n", input);
        return 1;
    }

    printf("Files to send:\n");
    for (auto &[name, path] : files)
        printf("  %s (%lu bytes)\n", name.c_str(), (unsigned long)fs::file_size(path));

    NxUsb usb;
    if (!usb.open())
        return 1;

    printf("Connected to Nintendo Switch\n");

    std::string filelist;
    for (auto &[name, path] : files)
        filelist += name + "\n";

    uint8_t filelist_size[4];
    int_to_le32(filelist_size, (uint32_t)filelist.size());

    if (!usb.write(TUL0, sizeof(TUL0))) return 1;
    if (!usb.write(filelist_size, 4)) return 1;
    if (!usb.write(PADDING, sizeof(PADDING))) return 1;
    if (!usb.write((const uint8_t*)filelist.data(), (int)filelist.size())) return 1;

    printf("Sent file list (%zu files), waiting for commands...\n", files.size());

    while (true) {
        auto reply = usb.read();
        if (reply.empty())
            return 1;

        if (reply.size() < 12 || memcmp(reply.data(), "TUC0", 4) != 0)
            continue;

        uint8_t cmd = reply[8];

        if (cmd == 0x00) {
            printf("Transfer complete\n");
            return 0;
        }

        if (cmd != 0x01 && cmd != 0x02)
            continue;

        auto range_data = usb.read();
        if (range_data.size() < 16) {
            fprintf(stderr, "invalid range data\n");
            return 1;
        }

        uint8_t size_bytes[8];
        memcpy(size_bytes, range_data.data(), 8);
        uint64_t size = le64_to_uint(range_data.data());
        uint64_t offset = le64_to_uint(range_data.data() + 8);

        auto name_data = usb.read();
        std::string req_name(name_data.begin(), name_data.end());

        auto it = files.find(req_name);
        if (it == files.end()) {
            fprintf(stderr, "switch requested unknown file: %s\n", req_name.c_str());
            return 1;
        }

        printf("Sending: %s offset=%lu size=%lu\n",
            req_name.c_str(), (unsigned long)offset, (unsigned long)size);

        if (!usb.write(STANDARD_REPLY, sizeof(STANDARD_REPLY))) return 1;
        if (!usb.write(size_bytes, 8)) return 1;
        if (!usb.write(ZERO_12, sizeof(ZERO_12))) return 1;

        std::ifstream file(it->second, std::ios::binary);
        if (!file) {
            fprintf(stderr, "failed to open file: %s\n", it->second.c_str());
            return 1;
        }
        file.seekg(offset);

        uint64_t remaining = size;
        std::vector<uint8_t> chunk(CHUNK_SIZE);

        while (remaining > 0) {
            int to_read = (remaining > CHUNK_SIZE) ? CHUNK_SIZE : (int)remaining;
            file.read(reinterpret_cast<char*>(chunk.data()), to_read);
            if (!file) {
                fprintf(stderr, "file read error\n");
                return 1;
            }
            if (!usb.write(chunk, to_read))
                return 1;

            remaining -= to_read;

            double progress = (double)(size - remaining) / (double)size * 100.0;
            printf("\r  [%s] %.1f%%", req_name.c_str(), progress);
            fflush(stdout);
        }
        printf("\n");
    }
}