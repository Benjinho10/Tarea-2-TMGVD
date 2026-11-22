#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

class Args {
public:
    // banderas: claves que no llevan valor (p. ej. "sin-exacta").
    Args(int argc, char** argv, const std::set<std::string>& banderas = {}) {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a.rfind("--", 0) != 0) error("argumento inesperado: " + a);
            a = a.substr(2);
            if (banderas.count(a)) { kv_[a] = "1"; continue; }
            if (i + 1 >= argc) error("falta el valor de --" + a);
            kv_[a] = argv[++i];
        }
    }

    bool tiene(const std::string& k) const { return kv_.count(k) > 0; }

    std::string str(const std::string& k, const std::string& def = "") const {
        auto it = kv_.find(k);
        if (it != kv_.end()) return it->second;
        if (def.empty()) error("falta --" + k);
        return def;
    }
    double num(const std::string& k, double def) const {
        return tiene(k) ? std::strtod(kv_.at(k).c_str(), nullptr) : def;
    }
    uint64_t entero(const std::string& k, uint64_t def) const {
        return tiene(k) ? std::strtoull(kv_.at(k).c_str(), nullptr, 10) : def;
    }
    // Lista separada por comas: "1,2,3".
    std::vector<uint64_t> lista(const std::string& k, const std::vector<uint64_t>& def) const {
        if (!tiene(k)) return def;
        std::vector<uint64_t> v;
        std::stringstream ss(kv_.at(k));
        std::string x;
        while (std::getline(ss, x, ',')) if (!x.empty()) v.push_back(std::strtoull(x.c_str(), nullptr, 10));
        return v;
    }

    [[noreturn]] static void error(const std::string& m) {
        std::fprintf(stderr, "error: %s\n", m.c_str());
        std::exit(2);
    }

private:
    std::map<std::string, std::string> kv_;
};
