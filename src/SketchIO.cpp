#include "sketchpad/SketchIO.hpp"

#include <fstream>
#include <sstream>

#include "sketchcore/Shapes.hpp"
#include "sketchpad/Json.hpp"

namespace sketchpad {

using namespace sketchcore;

namespace {

JsonValue vec(Vec2 v) { return JsonValue::array({JsonValue::number(v.x), JsonValue::number(v.y)}); }

JsonValue toJson(const Shape& s) {
    using J = JsonValue;
    if (const auto* l = dynamic_cast<const Line*>(&s))
        return J::object({{"type", J::string("line")}, {"a", vec(l->a())}, {"b", vec(l->b())}});
    if (const auto* c = dynamic_cast<const Circle*>(&s))
        return J::object({{"type", J::string("circle")}, {"center", vec(c->center())}, {"radius", J::number(c->radius())}});
    if (const auto* r = dynamic_cast<const Rectangle*>(&s))
        return J::object({{"type", J::string("rectangle")}, {"origin", vec(r->origin())}, {"u", vec(r->u())}, {"v", vec(r->v())}});
    if (const auto* p = dynamic_cast<const Polygon*>(&s)) {
        J::Array pts;
        for (Vec2 v : p->vertices()) pts.push_back(vec(v));
        return J::object({{"type", J::string("polygon")}, {"points", J::array(std::move(pts))}});
    }
    throw FormatError("cannot serialize shape of type '" + s.name() + "'");
}

Vec2 readVec(const JsonValue& v) {
    const auto& a = v.asArray();
    if (a.size() != 2) throw FormatError("expected a [x, y] pair");
    return {a[0].asNumber(), a[1].asNumber()};
}

std::unique_ptr<Shape> shapeFromJson(const JsonValue& j) {
    const std::string& type = j.at("type").asString();
    if (type == "line") return std::make_unique<Line>(readVec(j.at("a")), readVec(j.at("b")));
    if (type == "circle") return std::make_unique<Circle>(readVec(j.at("center")), j.at("radius").asNumber());
    if (type == "rectangle")
        return std::make_unique<Rectangle>(readVec(j.at("origin")), readVec(j.at("u")), readVec(j.at("v")));
    if (type == "polygon") {
        std::vector<Vec2> pts;
        for (const auto& p : j.at("points").asArray()) pts.push_back(readVec(p));
        return std::make_unique<Polygon>(std::move(pts));
    }
    throw FormatError("unknown shape type '" + type + "'");
}

}  // namespace

std::string serializeScene(const Scene& scene) {
    std::string out = "{\"format\":\"sketchpad\",\"version\":1,\"shapes\":[";
    bool first = true;
    for (const auto& e : scene.entries()) {
        out += first ? "\n  " : ",\n  ";
        first = false;
        out += toJson(*e.shape).dump();
    }
    out += first ? "]}\n" : "\n]}\n";
    return out;
}

Scene deserializeScene(const std::string& text) {
    try {
        const JsonValue root = JsonValue::parse(text);
        if (root.type() != JsonValue::Type::Object) throw FormatError("top-level value must be an object");
        if (const JsonValue* fmt = root.get("format"); fmt && fmt->asString() != "sketchpad")
            throw FormatError("not a SketchPad file");
        const double version = root.at("version").asNumber();
        if (version != 1.0) throw FormatError("unsupported file version " + std::to_string(version));

        Scene scene;
        for (const auto& item : root.at("shapes").asArray()) scene.add(shapeFromJson(item));
        return scene;
    } catch (const FormatError&) {
        throw;
    } catch (const JsonError& e) {
        throw FormatError(std::string("invalid file: ") + e.what());
    } catch (const std::invalid_argument& e) {  // e.g. negative circle radius, <3 polygon vertices
        throw FormatError(std::string("invalid shape: ") + e.what());
    }
}

void saveScene(const Scene& scene, const std::filesystem::path& path) {
    const std::string text = serializeScene(scene);  // serialize first: never leave a half-written file
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) throw FormatError("cannot open '" + tmp.string() + "' for writing");
        out << text;
        out.flush();
        if (!out) throw FormatError("failed while writing '" + tmp.string() + "'");
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);  // atomic replace on POSIX
    if (ec) {
        std::filesystem::remove(tmp, ec);
        throw FormatError("cannot write '" + path.string() + "'");
    }
}

Scene loadScene(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw FormatError("cannot open '" + path.string() + "'");
    std::ostringstream buf;
    buf << in.rdbuf();
    return deserializeScene(buf.str());
}

}  // namespace sketchpad
