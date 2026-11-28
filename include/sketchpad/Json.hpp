#pragma once
// Tiny self-contained JSON value / parser / writer (RFC 8259 subset: no comments).
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace sketchpad {

class JsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    using Array = std::vector<JsonValue>;
    using Object = std::vector<std::pair<std::string, JsonValue>>;  // insertion-ordered

    JsonValue() = default;
    static JsonValue boolean(bool b);
    static JsonValue number(double d);
    static JsonValue string(std::string s);
    static JsonValue array(Array a = {});
    static JsonValue object(Object o = {});

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }

    // Typed accessors throw JsonError on a type mismatch.
    bool asBool() const;
    double asNumber() const;
    const std::string& asString() const;
    const Array& asArray() const;
    const Object& asObject() const;

    // Object lookup: get() returns nullptr when missing; at() throws.
    const JsonValue* get(const std::string& key) const;
    const JsonValue& at(const std::string& key) const;

    static JsonValue parse(const std::string& text);  // throws JsonError
    std::string dump() const;                         // compact; throws on NaN/Inf

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    double number_ = 0.0;
    std::string string_;
    Array array_;
    Object object_;
};

}  // namespace sketchpad
