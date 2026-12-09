func cube(i: *Int32)
  set i.* = i.* * i.* * i.*
end

func square(i: *Int32)
  set i.* = i.* * i.*
end

func main() -> Int32
  x = 8
  square(&x)

  show x

  y = 3
  cube(&y)

  show y

  return 0
end
