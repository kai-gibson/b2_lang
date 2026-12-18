#include "types.h"

void hash_combine(size_t& seed, size_t v) {
  seed ^= v + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}

auto Type::hash_fields() const -> size_t { return 0; }

auto Type::hash() const -> size_t {
  auto seed = std::hash<uint8_t>{}(static_cast<uint8_t>(kind_));
  hash_combine(seed, hash_fields());

  return seed;
}

auto Type::equals(const Type& other) const -> bool {
  return kind_ == other.kind_ && equals_fields(other);
}

auto TypeInterner::from_kind(TypeKind kind) -> Type* {
  switch (kind) {
    case TypeKind::Bool:
      return get_bool();
    case TypeKind::Int8:
      return get_int8();
    case TypeKind::Int16:
      return get_int16();
    case TypeKind::Int32:
      return get_int32();
    case TypeKind::Int64:
      return get_int64();
    case TypeKind::UInt8:
      return get_uint8();
    case TypeKind::UInt16:
      return get_uint16();
    case TypeKind::UInt32:
      return get_uint32();
    case TypeKind::UInt64:
      return get_uint64();
    case TypeKind::Float32:
      return get_float32();
    case TypeKind::Float64:
      return get_float64();
    case TypeKind::IntLiteral:
      return get_int_literal();
    case TypeKind::FloatLiteral:
      return get_float_literal();
    case TypeKind::Unit:
      return get_unit();
    default:
      return nullptr;
  }
}

auto TypeInterner::from_str(const std::string& s) -> Type* {
  auto t = PRIMITIVE_TYPES.find(s);
  if (!t.has_value()) return nullptr;
  return from_kind(*t);
}

auto TypeInterner::get_pointer(Type* base) -> Type* {
  return get<PointerType>(base);
}

auto TypeInterner::get_int_literal() -> Type* { return get<IntLiteralType>(); }
auto TypeInterner::get_int8() -> Type* { return get<Int8Type>(); }
auto TypeInterner::get_int16() -> Type* { return get<Int16Type>(); }
auto TypeInterner::get_int32() -> Type* { return get<Int32Type>(); }
auto TypeInterner::get_int64() -> Type* { return get<Int64Type>(); }

auto TypeInterner::get_uint8() -> Type* { return get<UInt8Type>(); }
auto TypeInterner::get_uint16() -> Type* { return get<UInt16Type>(); }
auto TypeInterner::get_uint32() -> Type* { return get<UInt32Type>(); }
auto TypeInterner::get_uint64() -> Type* { return get<UInt64Type>(); }

auto TypeInterner::get_bool() -> Type* { return get<BoolType>(); }
auto TypeInterner::get_float_literal() -> Type* {
  return get<FloatLiteralType>();
}
auto TypeInterner::get_float32() -> Type* { return get<Float32Type>(); }
auto TypeInterner::get_float64() -> Type* { return get<Float64Type>(); }
auto TypeInterner::get_unit() -> Type* { return get<UnitType>(); }

auto TypeInterner::get_function(Type* return_type, std::span<Type*> params)
    -> FunctionType* {
  return get<FunctionType>(return_type, params);
}

auto TypeInterner::get_array(uint64_t size, Type* base) -> Type* {
  return get<ArrayType>(size, base);
}

auto TypeInterner::get_slice(Type* base) -> SliceType* {
  return get<SliceType>(base);
}

auto binary_op_rule(BinaryOperation op) -> BinaryOpRule {
  switch (op) {
    case BinaryOperation::Add:
    case BinaryOperation::Subtract:
    case BinaryOperation::Multiply:
    case BinaryOperation::Divide:
      return {.return_type = BinaryReturnType::Same,
              .type_flags = {TypeFlag::Integer, TypeFlag::Float}};
    case BinaryOperation::Less:
    case BinaryOperation::LessEqual:
    case BinaryOperation::Greater:
    case BinaryOperation::GreaterEqual:
      return {.return_type = BinaryReturnType::Bool,
              .type_flags = {TypeFlag::Integer, TypeFlag::Float}};
    case BinaryOperation::Equal:
    case BinaryOperation::NotEqual:
      return {.return_type = BinaryReturnType::Bool,
              .type_flags = {TypeFlag::Bool, TypeFlag::Ptr, TypeFlag::Integer,
                             TypeFlag::Float}};
    case BinaryOperation::And:
    case BinaryOperation::Or:
      return {.return_type = BinaryReturnType::Bool,
              .type_flags = {TypeFlag::Bool}};
  }
}

auto set_all() -> bitset<TypeFlag> { return bitset<TypeFlag>().set(); }

auto unary_op_rule(UnaryOperation op) -> UnaryOpRule {
  switch (op) {
    case UnaryOperation::Negative:
      return {.return_type = UnaryReturnType::Same,
              .type_flags = {TypeFlag::Integer, TypeFlag::Float}};
    case UnaryOperation::Not:
      return {.return_type = UnaryReturnType::Same,
              .type_flags = {TypeFlag::Bool}};
  }
}

auto Type::flags() const -> bitset<TypeFlag> {
  switch (this->kind()) {
    case TypeKind::Int8:
    case TypeKind::Int16:
    case TypeKind::Int32:
    case TypeKind::Int64:
      return {TypeFlag::Integer, TypeFlag::Signed};

    case TypeKind::UInt8:
    case TypeKind::UInt16:
    case TypeKind::UInt32:
    case TypeKind::UInt64:
    case TypeKind::IntLiteral:
      return {TypeFlag::Integer};

    case TypeKind::Float32:
    case TypeKind::Float64:
    case TypeKind::FloatLiteral:
      return {TypeFlag::Float, TypeFlag::Signed};

    case TypeKind::Bool:
      return {TypeFlag::Bool};

    case TypeKind::Pointer:
      return {TypeFlag::Ptr};

    case TypeKind::Array:
      return {TypeFlag::Array, TypeFlag::Indexable};

    case TypeKind::Slice:
      return {TypeFlag::Slice, TypeFlag::Indexable};

    case TypeKind::String:
    case TypeKind::Unit:
    case TypeKind::Function:
      return bitset<TypeFlag>{};
  }
}

auto is_float(Type* type) -> bool {
  switch (type->kind()) {
    case TypeKind::Float32:
    case TypeKind::Float64:
      return true;
    default:
      return false;
  }
}
