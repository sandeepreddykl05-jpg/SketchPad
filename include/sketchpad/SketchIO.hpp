#pragma once
#include <filesystem>
#include <stdexcept>
#include <string>

#include "sketchcore/Scene.hpp"

namespace sketchpad {

class FormatError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// File format (JSON, version 1):
//   {"format":"sketchpad","version":1,"shapes":[
//     {"type":"line","a":[x,y],"b":[x,y]},
//     {"type":"circle","center":[x,y],"radius":r},
//     {"type":"rectangle","origin":[x,y],"u":[x,y],"v":[x,y]},
//     {"type":"polygon","points":[[x,y],...]} ]}
// Numbers are written with 17 significant digits, so save -> load is bit-exact.
std::string serializeScene(const sketchcore::Scene& scene);
sketchcore::Scene deserializeScene(const std::string& text);  // throws FormatError

void saveScene(const sketchcore::Scene& scene, const std::filesystem::path& path);
sketchcore::Scene loadScene(const std::filesystem::path& path);  // throws FormatError

}  // namespace sketchpad
