#pragma once
// Host-side LittleFS for the tests: files live in memory, so a test can look
// at what was saved, damage it, or make the mount fail.

#include "Arduino.h"
#include <map>
#include <memory>
#include <vector>

namespace fake {
extern std::map<std::string, std::vector<uint8_t>> files;
extern bool mount_ok;      // LittleFS.begin() result
extern bool format_ok;     // LittleFS.format() result
extern int  format_calls;
extern int  write_opens;   // files opened for writing (flash writes)
}

class File {
public:
  File() {}
  File(const std::string& path, bool write) : _path(path), _write(write), _ok(true) {
    if (write) fake::files[path].clear();
  }
  explicit operator bool() const { return _ok; }

  int read(uint8_t* b, size_t n) {
    std::vector<uint8_t>& d = fake::files[_path];
    size_t k = 0;
    while (k < n && _pos < d.size()) b[k++] = d[_pos++];
    return (int)k;
  }
  size_t write(const uint8_t* b, size_t n) {
    std::vector<uint8_t>& d = fake::files[_path];
    for (size_t k = 0; k < n; k++) {
      if (_pos < d.size()) d[_pos] = b[k]; else d.push_back(b[k]);
      _pos++;
    }
    return n;
  }
  bool seek(size_t p) { _pos = p; return true; }
  void close() { _ok = false; }

private:
  std::string _path;
  bool _write = false;
  bool _ok = false;
  size_t _pos = 0;
};

class FakeLittleFS {
public:
  bool begin() { return fake::mount_ok; }
  bool format() { fake::format_calls++; if (fake::format_ok) { fake::files.clear(); fake::mount_ok = true; } return fake::format_ok; }
  bool exists(const char* p) { return fake::files.count(p) > 0; }
  File open(const char* p, const char* mode) {
    const bool w = mode && mode[0] == 'w';
    if (!w && !exists(p)) return File();
    if (w) fake::write_opens++;
    return File(p, w);
  }
  bool rename(const char* a, const char* b) {
    auto it = fake::files.find(a);
    if (it == fake::files.end()) return false;
    fake::files[b] = it->second;
    fake::files.erase(a);
    return true;
  }
  bool remove(const char* p) { return fake::files.erase(p) > 0; }
};
extern FakeLittleFS LittleFS;
