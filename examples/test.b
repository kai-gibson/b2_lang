func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]
  slice = &array

  show slice.length
  show slice[5]
  return slice[4]
end
