#ifndef SCRATCH_TYPES_H
#define SCRATCH_TYPES_H
#include <cstdint>

enum class TypeKind : uint8_t {
  Int,
  Float,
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

struct Type;

struct PointerType {
  Type* base{};
};

struct ArrayType {
  uint64_t size;
  Type* base{};
};

struct IntType {
  bool is_signed;
  uint8_t bits;
};

struct FloatType {
  uint8_t bits;
};

struct FunctionType {
  uint8_t param_count;
  Type* return_type{};
  Type* first_param{};
};

struct SliceType {
  Type* base;
};

struct Type {
  TypeKind kind;

  union {
    PointerType pointer_type;
    ArrayType array_type;
    IntType int_type;
    FloatType float_type;
    struct {
    } int_literal;
    struct {
    } float_literal;
    FunctionType function_type;
    SliceType slice_type;

  } data;
};

void traverse() {
  auto int_type = Type{
      .kind = TypeKind::Int,
      .data = {.int_type = IntType{.is_signed = false, .bits = 32}},
  };

  switch (int_type.kind) {
    case TypeKind::Pointer:
    std::cout << std::format("{}
  };
}
#endif  // SCRATCH_TYPES_H
