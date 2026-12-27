func sum(slice: []Int32) -> Int32
  index: UInt64 = 0
  sum = 0
  loop 
    if index >= slice.length break end
                                       
    set sum = sum + slice[index] 
    set index = index + 1
  end
                                       
  return sum
end

func main() -> Int32
  array = [1, 2, 3, 4, 5, 6, 7, 8]

  return sum(&array)
end
