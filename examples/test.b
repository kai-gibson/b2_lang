func cubed(i: *Int32)
  set i.* = i.* * i.* * i.*
end

func main() -> Int32
  x = 3
  cubed(&x)

  show x
  return 10
end
