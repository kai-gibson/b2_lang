func length(slice: []Int32) -> Int64
  return slice.length 
end

func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]
  slice = &array
  another_slice = slice

  show length(&array)

  return 0
end
