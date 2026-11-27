# Arrays

Arrays allow you to store multiple values of the same type in a single variable.

In Kir, arrays can be created using array literals or the `new` keyword. Arrays support indexing, element modification, and multiple dimensions.

## Creating Arrays

You can create an array by placing values inside square brackets, separated by commas.

```kir
imp "kir/io/println"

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

The type `int[]` represents an array of integers.

Kir can infer the array type from its elements:

```kir
imp "kir/io/println"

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

All elements must have the same type.

When an array type is explicitly declared, its elements are checked against the declared element type.

```kir
fun main() {
    let numbers: byte[] = [10, 20, 30]
}
```

An empty array literal cannot infer its element type. You must declare the array type explicitly:

```kir
let numbers: int[] = []
```

## Accessing Elements

You can access an element using its index inside square brackets.

```kir
imp "kir/io/println"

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

Array indexes start at `0`.

For an array containing four elements, the valid indexes are `0`, `1`, `2`, and `3`.

The index must have the non-nullable type `int`.

Accessing an index outside the array's bounds can cause a runtime error.

## Modifying Elements

You can modify an existing array element using assignment.

```kir
imp "kir/io/println"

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

Only the element at index `1` changes.

The assigned value must be compatible with the array's element type.

An array declared with `let` can still have its elements modified. `let` prevents reassignment of the variable, not modification of the array contents.

## Array Length

Use the `.length` property to get the number of elements in an array.

```kir
imp "kir/io/println"

fun main() {
    let numbers = [10, 20, 30]

    println(numbers.length)
}
```

Output:

```text
3
```

The `.length` property returns the array's length as an `int`.

You can also use it to access the last element:

```kir
imp "kir/io/println"

fun main() {
    let numbers = [10, 20, 30, 40, 50]

    println(numbers[numbers.length - 1])
}
```

Output:

```text
50
```

The `.length` property is read-only.

## Creating Arrays with `new`

You can create an array with a specified size using the `new` keyword.

```kir
imp "kir/io/println"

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

You can also use a variable to specify the size:

```kir
imp "kir/io/println"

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

Each array dimension must be a non-nullable `int` expression.

Negative array dimensions are rejected by the compiler when they are known at compile time.

## Multidimensional Arrays

Kir supports multidimensional arrays using multiple pairs of square brackets.

For example, `int[][]` represents an array of integer arrays.

You can create a multidimensional array using `new`:

```kir
imp "kir/io/println"

fun main() {
    let matrix: int[][] = new int[3][4]

    println(matrix.length)
    println(matrix[0].length)
}
```

The expression `new int[3][4]` creates an array with two dimensions.

You can access elements by chaining indexes:

```kir
imp "kir/io/println"

fun main() {
    let matrix: int[][] = new int[2][3]

    matrix[0][0] = 10
    matrix[0][1] = 20
    matrix[1][0] = 30

    println(matrix[0][0])
    println(matrix[0][1])
    println(matrix[1][0])
}
```

Output:

```text
10
20
30
```

Each additional dimension adds another array level.

## Iterating Over Arrays

You can use a `for` loop to iterate over array indexes.

```kir
imp "kir/io/println"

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

The range starts at `0` and ends at `numbers.length - 1`.

Make sure the array is not empty before using this range to access its elements.

## Complete Example

This example combines array creation, modification, indexing, and the `.length` property.

```kir
imp "kir/io/println"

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

## Summary

- Use `[]` to create an array literal.
- Use `type[]` to declare an array type.
- Kir supports array type inference.
- All elements in an inferred array must have the same type.
- Use indexes to access and modify elements.
- Array indexes start at `0`.
- Use `.length` to get the number of elements.
- Use `new` to create arrays with specified dimensions.
- Use multiple dimensions for multidimensional arrays.
- Use `for` loops to iterate over array elements.