#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>

#include "sketchcore/SketchCore.hpp"
#include "sketchpad/SketchIO.hpp"

using namespace sketchcore;
using namespace sketchpad;

namespace {

// Exact (bit-for-bit) structural comparison of two scenes.
bool sameVec(Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; }

bool sameShape(const Shape& a, const Shape& b) {
    if (a.name() != b.name()) return false;
    if (auto* x = dynamic_cast<const Line*>(&a)) { auto* y = static_cast<const Line*>(&b); return sameVec(x->a(), y->a()) && sameVec(x->b(), y->b()); }
    if (auto* x = dynamic_cast<const Circle*>(&a)) { auto* y = static_cast<const Circle*>(&b); return sameVec(x->center(), y->center()) && x->radius() == y->radius(); }
    if (auto* x = dynamic_cast<const Rectangle*>(&a)) { auto* y = static_cast<const Rectangle*>(&b); return sameVec(x->origin(), y->origin()) && sameVec(x->u(), y->u()) && sameVec(x->v(), y->v()); }
    if (auto* x = dynamic_cast<const Polygon*>(&a)) {
        auto* y = static_cast<const Polygon*>(&b);
        if (x->vertices().size() != y->vertices().size()) return false;
        for (std::size_t i = 0; i < x->vertices().size(); ++i) if (!sameVec(x->vertices()[i], y->vertices()[i])) return false;
        return true;
    }
    return false;
}

bool sameScene(const Scene& a, const Scene& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (!sameShape(*a.entries()[i].shape, *b.entries()[i].shape)) return false;
    return true;
}

Scene sampleScene() {
    Scene s;
    s.emplace<Line>(Vec2{0.1, 0.2}, Vec2{-3.3, 1.0 / 3.0});
    s.emplace<Circle>(Vec2{1e-7, -2.5e5}, 0.7);
    auto rect = Rectangle::fromCorners({1, 1}, {4.5, 3.25});
    rect.rotate(0.37, {2, 2});  // arbitrary non-trivial doubles
    s.emplace<Rectangle>(rect);
    s.emplace<Polygon>(std::vector<Vec2>{{0, 0}, {5, 0}, {5, 5}, {2.5, 2.1}, {0, 5}});
    return s;
}

}  // namespace

TEST(SketchIO, RoundTripIsExactForAllShapeTypes) {
    Scene original = sampleScene();
    Scene loaded = deserializeScene(serializeScene(original));
    EXPECT_TRUE(sameScene(original, loaded));
}

TEST(SketchIO, RoundTripPreservesZOrder) {
    Scene s;
    s.emplace<Circle>(Vec2{0, 0}, 1.0);
    s.emplace<Line>(Vec2{0, 0}, Vec2{1, 1});
    Scene t = deserializeScene(serializeScene(s));
    EXPECT_EQ(t.entries()[0].shape->name(), "circle");
    EXPECT_EQ(t.entries()[1].shape->name(), "line");
}

TEST(SketchIO, EmptySceneRoundTrips) {
    Scene t = deserializeScene(serializeScene(Scene{}));
    EXPECT_TRUE(t.empty());
}

TEST(SketchIO, SerializeTwiceIsStable) {
    Scene s = sampleScene();
    const std::string once = serializeScene(s);
    EXPECT_EQ(once, serializeScene(deserializeScene(once)));
}

TEST(SketchIO, FileRoundTrip) {
    const auto path = std::filesystem::temp_directory_path() / "sketchpad_roundtrip_test.json";
    Scene original = sampleScene();
    saveScene(original, path);
    EXPECT_FALSE(std::filesystem::exists(path.string() + ".tmp"));  // temp file cleaned up
    Scene loaded = loadScene(path);
    EXPECT_TRUE(sameScene(original, loaded));
    std::filesystem::remove(path);
}

TEST(SketchIO, SaveOverwritesExistingFile) {
    const auto path = std::filesystem::temp_directory_path() / "sketchpad_overwrite_test.json";
    Scene a; a.emplace<Circle>(Vec2{0, 0}, 1.0);
    Scene b = sampleScene();
    saveScene(a, path);
    saveScene(b, path);
    EXPECT_TRUE(sameScene(b, loadScene(path)));
    std::filesystem::remove(path);
}

TEST(SketchIO, LoadMissingFileThrowsFormatError) {
    EXPECT_THROW(loadScene("/definitely/not/here.json"), FormatError);
}

TEST(SketchIO, SaveToUnwritableLocationThrows) {
    Scene s;
    EXPECT_THROW(saveScene(s, "/definitely/not/here/out.json"), FormatError);
}

TEST(SketchIO, MalformedJsonThrowsFormatError) {
    EXPECT_THROW(deserializeScene("{not json"), FormatError);
    EXPECT_THROW(deserializeScene(""), FormatError);
    EXPECT_THROW(deserializeScene("[]"), FormatError);  // wrong top-level type
}

TEST(SketchIO, RejectsWrongVersionOrFormat) {
    EXPECT_THROW(deserializeScene(R"({"format":"sketchpad","version":2,"shapes":[]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"format":"other","version":1,"shapes":[]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"format":"sketchpad","shapes":[]})"), FormatError);
}

TEST(SketchIO, RejectsUnknownShapeTypeAndMissingFields) {
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"star"}]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"circle","center":[0,0]}]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"line","a":[0],"b":[1,1]}]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"line","a":["x",0],"b":[1,1]}]})"), FormatError);
}

TEST(SketchIO, RejectsInvalidGeometryInsteadOfCrashing) {
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"circle","center":[0,0],"radius":-1}]})"), FormatError);
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"polygon","points":[[0,0],[1,1]]}]})"), FormatError);
}

TEST(SketchIO, FailedLoadLeavesNoPartialScene) {
    // The second shape is invalid; the call must throw rather than return half a scene.
    EXPECT_THROW(deserializeScene(R"({"version":1,"shapes":[{"type":"line","a":[0,0],"b":[1,1]},{"type":"bogus"}]})"), FormatError);
}
