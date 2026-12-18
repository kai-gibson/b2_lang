func at(slice: []Int32, index: UInt64) -> Int32
  return slice[index]
end

func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]

  slice = &array

  show slice[8]
  return 0
end
