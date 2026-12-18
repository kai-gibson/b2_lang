func length(slice: []Int32) -> UInt64
  return slice.length 
end

func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]
  slice = &array
  another_slice = slice

  show slice.length + length(&array) + length(another_slice)
  return 0
end

