# Arrays

Arrays allow you to store multiple values of the same type in a single variable.

In Kir, you can create arrays using array literals or the `new` keyword. You can access and modify individual elements using their indexes.

## Creating Arrays

You can create an array by placing values inside square brackets, separated by commas.

```kir
fun main() {
    let numbers: int[] = [10, 20, 30]

    println(numbers[0])
    println(numbers[1])
    println(numbers[2])
}
```

Output:

```text
10
20
30
```

The type `int[]` means an array of integers.

Kir can infer the element type from the values:

```kir
fun main() {
    let numbers = [10, 20, 30]
    let names = ["Kir", "KVM"]

    println(numbers[0])
    println(names[0])
}
```

Output:

```text
10
Kir
```

All elements in an array must have compatible types.

## Accessing Elements

You can access an element by writing the array name followed by an index in square brackets.

```kir
fun main() {
    let numbers = [10, 20, 30, 40]

    println(numbers[0])
    println(numbers[2])
    println(numbers[3])
}
```

Output:

```text
10
30
40
```

Array indexes start at `0`, not `1`.

For an array containing four elements, the indexes are `0`, `1`, `2`, and `3`.

Make sure the index is within the array's bounds. An invalid index can cause a runtime error.

## Modifying Elements

You can change an existing array element by assigning a new value to its index.

```kir
fun main() {
    let numbers = [10, 20, 30]

    numbers[1] = 50

    println(numbers[0])
    println(numbers[1])
    println(numbers[2])
}
```

Output:

```text
10
50
30
```

Only the element at index `1` changes. The other elements remain unchanged.

The assigned value must be compatible with the array's element type.

## Array Length

Use the `.length` property to get the number of elements in an array.

```kir
fun main() {
    let numbers = [10, 20, 30]

    println(numbers.length)
}
```

Output:

```text
3
```

The `.length` property returns an `int`.

You can use it when working with arrays of different lengths.

```kir
fun main() {
    let numbers = [10, 20, 30, 40, 50]

    println(numbers.length)
    println(numbers[numbers.length - 1])
}
```

Output:

```text
5
50
```

The expression `numbers.length - 1` gives the index of the last element in a non-empty array.

The `.length` property is read-only. You cannot assign a new value to it.

## Creating Arrays with `new`

You can create an array with a specified size using the `new` keyword.

```kir
fun main() {
    let numbers: int[] = new int[5]

    println(numbers.length)
}
```

Output:

```text
5
```

The expression `new int[5]` creates an integer array with five elements.

The array dimension must have the non-nullable type `int`.

You can use a variable to specify the size:

```kir
fun main() {
    let size: int = 4
    let numbers: int[] = new int[size]

    println(numbers.length)
}
```

Output:

```text
4
```

An empty array literal is different from an array created with `new`. Since an empty literal contains no elements from which to infer a type, you must specify its array type explicitly.

```kir
let numbers: int[] = []
```

## Iterating Over Arrays

You can use a `for` loop to access every element in an array.

```kir
fun main() {
    let numbers = [10, 20, 30, 40]

    for i in 0..numbers.length - 1 {
        println(numbers[i])
    }
}
```

Output:

```text
10
20
30
40
```

The variable `i` represents the index of the current element.

The range starts at `0` and ends at `numbers.length - 1`, because array indexes start at zero.

Make sure the array is not empty before using this range to access its elements.

## Complete Example

This example combines array creation, element modification, indexing, and the `.length` property.

```kir
fun main() {
    let numbers: int[] = [5, 10, 15]

    numbers[0] = 100

    println("Length:")
    println(numbers.length)

    println("Elements:")

    for i in 0..numbers.length - 1 {
        println(numbers[i])
    }
}
```

Output:

```text
Length:
3
Elements:
100
10
15
```

## That's It!

Arrays let you store and work with multiple values using a single variable.

- Use `[]` to create an array literal.
- Use `type[]` to declare an array type.
- Use indexes to access and modify elements.
- Use `.length` to get the number of elements.
- Use `new` to create an array with a specified size.
- Use `for` to iterate over array elements.