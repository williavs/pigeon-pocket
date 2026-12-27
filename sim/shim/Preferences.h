// Minimal file-backed Preferences shim for PC simulator tests.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

class Preferences {
  std::string path = "/tmp/tinsel-prefs.dat";
  std::map<std::string, std::vector<uint8_t>> kv;
  static constexpr uint32_t MAGIC = 0x50524631u; // "PRF1"

  void loadFile() {
    kv.clear();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return;
    uint32_t magic = 0, n = 0;
    if (fread(&magic, 4, 1, f) != 1 || magic != MAGIC || fread(&n, 4, 1, f) != 1 || n > 256) {
      fclose(f);
      return;
    }
    for (uint32_t i = 0; i < n; i++) {
      uint32_t kl = 0, vl = 0;
      if (fread(&kl, 4, 1, f) != 1 || kl > 64) break;
      std::string k(kl, '\0');
      if (kl && fread(&k[0], 1, kl, f) != kl) break;
      if (fread(&vl, 4, 1, f) != 1 || vl > 65536) break;
      std::vector<uint8_t> v(vl);
      if (vl && fread(v.data(), 1, vl, f) != vl) break;
      kv[k] = std::move(v);
    }
    fclose(f);
  }

  bool saveFile() const {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return false;
    uint32_t magic = MAGIC, n = (uint32_t)kv.size();
    bool ok = fwrite(&magic, 4, 1, f) == 1 && fwrite(&n, 4, 1, f) == 1;
    for (const auto &e : kv) {
      uint32_t kl = (uint32_t)e.first.size(), vl = (uint32_t)e.second.size();
      ok = ok && fwrite(&kl, 4, 1, f) == 1 && (!kl || fwrite(e.first.data(), 1, kl, f) == kl);
      ok = ok && fwrite(&vl, 4, 1, f) == 1 && (!vl || fwrite(e.second.data(), 1, vl, f) == vl);
    }
    fclose(f);
    return ok;
  }

public:
  void setPath(const char *p) { path = p ? p : "/tmp/tinsel-prefs.dat"; loadFile(); }
  void reload() { loadFile(); }
  bool begin(const char *, bool = false) { loadFile(); return true; }
  bool clear() { kv.clear(); return saveFile(); }

  int32_t getInt(const char *key, int32_t def = 0) const {
    auto it = kv.find(key);
    if (it == kv.end() || it->second.size() != sizeof(int32_t)) return def;
    int32_t v = def;
    memcpy(&v, it->second.data(), sizeof(v));
    return v;
  }

  size_t putInt(const char *key, int32_t val) {
    std::vector<uint8_t> v(sizeof(int32_t));
    memcpy(v.data(), &val, sizeof(val));
    kv[key] = std::move(v);
    return saveFile() ? sizeof(int32_t) : 0;
  }

  size_t getBytesLength(const char *key) const {
    auto it = kv.find(key);
    return it == kv.end() ? 0 : it->second.size();
  }

  size_t getBytes(const char *key, void *buf, size_t maxLen) const {
    auto it = kv.find(key);
    if (it == kv.end() || !buf) return 0;
    size_t n = it->second.size() < maxLen ? it->second.size() : maxLen;
    if (n) memcpy(buf, it->second.data(), n);
    return n;
  }

  size_t putBytes(const char *key, const void *val, size_t len) {
    if (!val && len) return 0;
    const uint8_t *p = (const uint8_t *)val;
    kv[key].assign(p, p + len);
    return saveFile() ? len : 0;
  }
};
