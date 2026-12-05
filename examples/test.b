func sum(a: Float64, b: Float64) -> Float64
  return (a + b) * (a - b)
end

func square(f: *Float64)
  set f.* = f.* * f.*
end

func main() -> Int32
  f = 10.32
  show f
end
