func length(slice: []Int32) -> Int64
  return slice.length 
end

func sum_array(array: [4]Int32) -> Int64
  return 99
end


func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]
  slice = &array
  another_slice = slice

  show sum_array([1, 2, 3, 4])
  show slice.length + length(&array) + length(another_slice)
  return 0
end

