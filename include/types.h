#ifndef TYPE_EXAMPLE_H
#define TYPE_EXAMPLE_H

// #include <boost/container_hash/hash.hpp>
#include <cstdint>
#include <magic_enum/magic_enum_containers.hpp>
#include <memory_resource>
#include <span>
#include <unordered_set>

#include "operation.h"
#include "utils/container.h"
using magic_enum::containers::bitset;

enum class TypeKind : uint8_t {
  Int8,
  Int16,
  Int32,
  Int64,
  UInt8,
  UInt16,
  UInt32,
  UInt64,
  Float32,
  Float64,
  IntLiteral,
  FloatLiteral,
  String,
  Bool,
  Pointer,
  Unit,
  Function,
  Array,
  Slice,
};

enum class TypeFlag : uint8_t {
  Integer,
  Signed,
  Float,
  Ptr,
  Bool,
  String,
  Array,
  Slice,
  Indexable,
};

constexpr auto PRIMITIVE_TYPES = to_static_map<std::string_view, TypeKind>({
    {"Bool", TypeKind::Bool},
    {"Int8", TypeKind::Int8},
    {"Int16", TypeKind::Int16},
    {"Int32", TypeKind::Int32},
    {"Int64", TypeKind::Int64},
    {"UInt8", TypeKind::UInt8},
    {"UInt16", TypeKind::UInt16},
    {"UInt32", TypeKind::UInt32},
    {"UInt64", TypeKind::UInt64},
    {"Float32", TypeKind::Float32},
    {"Float64", TypeKind::Float64},
    {"String", TypeKind::String},
});

constexpr auto ALL_TYPES = to_static_map<std::string_view, TypeKind>({
    {"Int8", TypeKind::Int8},
    {"Int16", TypeKind::Int16},
    {"Int32", TypeKind::Int32},
    {"Int64", TypeKind::Int64},
    {"UInt8", TypeKind::UInt8},
    {"UInt16", TypeKind::UInt16},
    {"UInt32", TypeKind::UInt32},
    {"UInt64", TypeKind::UInt64},
    {"Float32", TypeKind::Float32},
    {"Float64", TypeKind::Float64},
    {"IntLiteral", TypeKind::IntLiteral},
    {"FloatLiteral", TypeKind::FloatLiteral},
    {"String", TypeKind::String},
    {"Bool", TypeKind::Bool},
    {"Pointer", TypeKind::Pointer},
});

void hash_combine(size_t& seed, size_t v);

class Type {
 public:
  Type(TypeKind kind) : kind_(kind) {}

  virtual ~Type() = default;

  [[nodiscard]] auto kind() const -> TypeKind { return this->kind_; };
  [[nodiscard]] auto flags() const -> bitset<TypeFlag>;

  [[nodiscard]] auto hash() const -> size_t;
  [[nodiscard]] auto equals(const Type& other) const -> bool;

 protected:
  [[nodiscard]] virtual auto hash_fields() const -> size_t;
  [[nodiscard]] virtual auto equals_fields(const Type&) const -> bool {
    return true;
  }

 private:
  TypeKind kind_;
};

struct PointerType : public Type {
  static constexpr TypeKind KIND = TypeKind::Pointer;
  PointerType(Type* base) : Type(KIND), base(base) {}

  Type* base;

 protected:
  [[nodiscard]] auto hash_fields() const -> size_t override {
    return std::hash<const Type*>{}(base);
  }
  [[nodiscard]] auto equals_fields(const Type& other) const -> bool override {
    return base == static_cast<const PointerType&>(other).base;
  }
};

struct ArrayType : public Type {
  static constexpr TypeKind KIND = TypeKind::Array;
  ArrayType(uint64_t size, Type* base) : Type(KIND), size(size), base(base) {}

  uint64_t size;
  Type* base;

 protected:
  [[nodiscard]] auto hash_fields() const -> size_t override {
    auto seed = std::hash<const Type*>{}(base);
    hash_combine(seed, std::hash<uint64_t>{}(size));
    return seed;
  }

  [[nodiscard]] auto equals_fields(const Type& other) const -> bool override {
    auto other_arr = static_cast<const ArrayType&>(other);
    return base == other_arr.base && size == other_arr.size;
  }
};

struct Int8Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Int8;
  Int8Type() : Type(KIND) {}
};

struct Int16Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Int16;
  Int16Type() : Type(KIND) {}
};

struct Int32Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Int32;
  Int32Type() : Type(KIND) {}
};

struct Int64Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Int64;
  Int64Type() : Type(KIND) {}
};

struct UInt8Type : public Type {
  static constexpr TypeKind KIND = TypeKind::UInt8;
  UInt8Type() : Type(KIND) {}
};

struct UInt16Type : public Type {
  static constexpr TypeKind KIND = TypeKind::UInt16;
  UInt16Type() : Type(KIND) {}
};

struct UInt32Type : public Type {
  static constexpr TypeKind KIND = TypeKind::UInt32;
  UInt32Type() : Type(KIND) {}
};

struct UInt64Type : public Type {
  static constexpr TypeKind KIND = TypeKind::UInt64;
  UInt64Type() : Type(KIND) {}
};

struct Float32Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Float32;
  Float32Type() : Type(KIND) {}
};

struct Float64Type : public Type {
  static constexpr TypeKind KIND = TypeKind::Float64;
  Float64Type() : Type(KIND) {}
};

struct IntLiteralType : public Type {
  static constexpr TypeKind KIND = TypeKind::IntLiteral;
  IntLiteralType() : Type(KIND) {}
};

struct FloatLiteralType : public Type {
  static constexpr TypeKind KIND = TypeKind::FloatLiteral;
  FloatLiteralType() : Type(KIND) {}
};

struct StringType : public Type {
  static constexpr TypeKind KIND = TypeKind::String;
  StringType() : Type(KIND) {}
};

struct BoolType : public Type {
  static constexpr TypeKind KIND = TypeKind::Bool;
  BoolType() : Type(KIND) {}
};

struct UnitType : public Type {
  static constexpr TypeKind KIND = TypeKind::Unit;
  UnitType() : Type(KIND) {}
};

struct FunctionType : public Type {
  static constexpr TypeKind KIND = TypeKind::Function;
  FunctionType(Type* return_type, std::span<Type*> params)
      : Type(KIND), return_type(return_type), parameters(params) {}

  Type* return_type;
  std::span<Type*> parameters;

 protected:
  [[nodiscard]] auto hash_fields() const -> size_t override {
    auto seed = std::hash<const Type*>{}(return_type);
    for (const auto& param : parameters) {
      hash_combine(seed, std::hash<const Type*>{}(param));
    }

    return seed;
  }

  [[nodiscard]] auto equals_fields(const Type& other) const -> bool override {
    auto other_func = static_cast<const FunctionType&>(other);
    if (return_type != other_func.return_type) {
      return false;
    }

    if (this->parameters.size() != other_func.parameters.size()) return false;

    for (size_t index = 0; index < this->parameters.size(); index++) {
      if (this->parameters[index] != other_func.parameters[index]) return false;
    }

    return true;
  }
};

struct SliceType : public Type {
  static constexpr TypeKind KIND = TypeKind::Slice;
  SliceType(Type* base) : Type(KIND), base(base) {}

  Type* base{};

 protected:
  [[nodiscard]] auto hash_fields() const -> size_t override {
    return std::hash<const Type*>{}(base);
  }
  [[nodiscard]] auto equals_fields(const Type& other) const -> bool override {
    return base == static_cast<const PointerType&>(other).base;
  }
};

enum class BinaryReturnType : uint8_t { Same, Bool };
enum class UnaryReturnType : uint8_t { Same };

struct BinaryOpRule {
  BinaryReturnType return_type;
  bitset<TypeFlag> type_flags;
};

struct UnaryOpRule {
  UnaryReturnType return_type;
  bitset<TypeFlag> type_flags;
};

auto binary_op_rule(BinaryOperation op) -> BinaryOpRule;
auto unary_op_rule(UnaryOperation op) -> UnaryOpRule;

template <class T>
auto cast(Type* type) -> T* {
  assert(type->kind() == T::KIND);

  return static_cast<T*>(type);
}

struct TypePtrHash {
  size_t operator()(const Type* t) const { return t->hash(); }
};

struct TypePtrEq {
  bool operator()(const Type* a, const Type* b) const {
    return a == b || a->equals(*b);
  }
};

class TypeInterner {
 private:
  std::pmr::monotonic_buffer_resource* arena;
  std::unordered_set<Type*, TypePtrHash, TypePtrEq> set;

  template <class T, class... Args>
  auto get(Args&&... args) -> T* {
    T candidate(std::forward<Args>(args)...);
    auto it = set.find(&candidate);
    if (it != set.end()) return static_cast<T*>(*it);

    std::pmr::polymorphic_allocator<> allocator{arena};
    auto obj = allocator.new_object<T>(std::move(candidate));

    set.insert(obj);
    return obj;
  }

 public:
  TypeInterner(std::pmr::monotonic_buffer_resource* arena) : arena(arena) {}
  auto from_str(const std::string& s) -> Type*;
  auto from_kind(TypeKind kind) -> Type*;

  auto get_pointer(Type* pointee) -> Type*;

  auto get_int_literal() -> Type*;
  auto get_int8() -> Type*;
  auto get_int16() -> Type*;
  auto get_int32() -> Type*;
  auto get_int64() -> Type*;

  auto get_uint8() -> Type*;
  auto get_uint16() -> Type*;
  auto get_uint32() -> Type*;
  auto get_uint64() -> Type*;

  auto get_bool() -> Type*;
  auto get_float_literal() -> Type*;
  auto get_float32() -> Type*;
  auto get_float64() -> Type*;
  auto get_unit() -> Type*;
  auto get_function(Type* return_type, std::span<Type*> params)
      -> FunctionType*;
  auto get_array(uint64_t size, Type* base) -> Type*;
  auto get_slice(Type* base) -> SliceType*;
};

// helpers
auto is_float(Type* type) -> bool;

#endif  // TYPE_EXAMPLE_H
