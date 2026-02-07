#pragma once

#include <map>
#include <string>
#include <filesystem>

std::map<std::string, std::filesystem::path> collect_files(const char *input);
int send_files(const char *input);