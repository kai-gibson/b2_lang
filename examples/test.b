func main() -> Int32
  array: [4]Int32 = [1, 2, 3, 4]

  index = 0
  sum = 0

  loop 
    if index >= array.length break end

    set sum = sum + array[index]
    set index = index + 1
  end

  return sum
end
