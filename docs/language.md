Kir Language Reference

Kir is a statically typed programming language with functions, classes, inheritance, generics, arrays, modules, enumerations, nullable types, and native interoperability.

Source files use the ".kir" extension.

---

Hello World

A minimal Kir program:

fun main() {
    println("Hello, world!")
}

"main" is the entry point of the program.

---

Comments

Kir supports single-line and multi-line comments.

Single-line comments

Use "#":

# This is a comment

fun main() {
    println("Hello") # Comment after code
}

Everything after "#" until the end of the line is ignored.

Multi-line comments

Use "#*" and "*#":

#*
This is a
multi-line comment.
*#

Multi-line comments may span multiple lines.

---

Variables

Variables are declared with "let".

let age = 16
let name = "Kir"
let enabled = true

An explicit type can be specified:

let age: int = 16
let name: string = "Kir"
let value: float = 3.14

Kir currently supports:

int
float
byte
string
bool
char

---

Types

Integer

let count: int = 123

Integer literals can use different bases:

let decimal = 123
let hexadecimal = 0x7B
let binary = 0b1111011
let octal = 0o173

Underscores can be used as digit separators:

let million = 1_000_000

Float

let pi: float = 3.14159

A float literal may use the "f" suffix:

let value = 3.14f

Byte

let value: byte = 255

String

let message: string = "Hello"

Boolean

let active: bool = true
let disabled: bool = false

Character

let letter: char = 'A'

---

Nullable Types

A type can be marked as nullable with "?".

let name: string? = null

A non-nullable value does not accept "null".

Nullable types are represented explicitly in the type system.

---

Functions

Functions are declared with "fun".

fun greet(name: string) {
    println(name)
}

Arguments use the form:

name: type

Example:

fun add(a: int, b: int) {
    println(a + b)
}

Return Types

A return type can be specified after the parameter list:

fun add(a: int, b: int): int {
    return a + b
}

A function without an explicit return type can be declared as:

fun greet() {
    println("Hello")
}

Calling Functions

greet("Kir")

let result = add(10, 20)

---

Return

Use "return" to return a value from a function.

fun square(value: int): int {
    return value * value
}

A return statement without a value is also supported:

return

---

Classes

Classes are declared with "class".

class Dog {
    let name: string

    Dog(name: string) {
        this.name = name
    }

    fun speak() {
        println("Woof!")
    }
}

Objects are created with "new".

let dog = new Dog("Bob")

---

Fields

Fields are declared with "let".

class Player {
    let name: string
    let score: int
}

A field may have an initializer:

class Player {
    let score: int = 0
}

Fields can also be declared without an initializer when an explicit type is provided.

---

"this"

Inside a class, "this" refers to the current object.

class Player {
    let score: int

    Player(score: int) {
        this.score = score
    }
}

Fields can be accessed through an object:

let player = new Player(100)

println(player.score)

---

Constructors

A class constructor uses the same name as the class.

class Point {
    let x: int
    let y: int

    Point(x: int, y: int) {
        this.x = x
        this.y = y
    }
}

Create an instance with:

let point = new Point(10, 20)

A constructor can accept multiple parameters:

class User {
    let name: string
    let age: int

    User(name: string, age: int) {
        this.name = name
        this.age = age
    }
}

---

Methods

Methods are functions declared inside a class.

class Dog {
    fun speak() {
        println("Woof!")
    }
}

Call a method with ".":

dog.speak()

Methods can accept parameters and return values:

class Calculator {
    fun multiply(a: int, b: int): int {
        return a * b
    }
}

---

Inheritance

A class can inherit from another class using ":".

class Animal {
    fun identify() {
        println("Animal")
    }
}

class Dog : Animal {
    fun bark() {
        println("Woof!")
    }
}

The derived class can use functionality inherited from its base class.

---

Class-Qualified Method Calls

Kir supports class-qualified method expressions using ":".

Animal:identify()

This form refers to a method through a class name rather than an object instance.

---

Visibility

Declarations can use "pub".

pub let version: string = "0.1.0"

pub fun greet() {
    println("Hello")
}

Classes and enums can also be public:

pub class Player {
}

pub enum Result {
}

Inside classes, fields and methods may also be public:

class Player {
    pub let name: string

    pub fun reset() {
    }
}

Declarations without "pub" use the default non-public visibility.

---

Generics

Kir supports generic functions and generic classes.

Generic Functions

A type parameter is declared between "<" and ">":

fun identity<T>(value: T): T {
    return value
}

The function can be called with an explicit type argument:

let number = identity<int>(123)
let text = identity<string>("hello")

Multiple type parameters are supported:

fun pair<T, U>(first: T, second: U) {
}

Generic Classes

Classes can also declare type parameters:

class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun get(): T {
        return this.value
    }
}

Create a generic object with:

let box = new Box<int>(123)

let textBox = new Box<string>("hello")

Generic classes can also use arrays:

class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun get(): T {
        return this.value
    }
}

Example:

let values = new Box<float[]>([1.5, 2.5, 3.5])

---

Arrays

Array types use "[]".

let numbers: int[] = [1, 2, 3]

Other element types are also possible:

let values: float[] = [1.5, 2.5, 3.5]
let names: string[] = ["A", "B", "C"]

Array Literals

let numbers = [1, 2, 3, 4]

Array Indexing

println(numbers[0])

Assignment to an array element is also supported:

numbers[0] = 10

Creating Arrays

Arrays can be created with "new":

let numbers = new int[10]

Multiple dimensions are supported by repeating brackets:

let matrix = new int[10][10]

---

Enums

Enums are declared with "enum".

enum Color {
    Red,
    Green,
    Blue
}

Enum constants may have arguments:

enum Value {
    Number(10),
    Other(20)
}

Enums can also contain fields and methods.

---

Packages

A package declaration uses "pkg".

pkg myapp

Nested package names use ".":

pkg myapp.graphics

A package declaration appears at the beginning of a source file.

---

Imports

Imports use "imp".

imp myapp/utils

Qualified import paths use "/":

imp graphics/render

---

Conditions

Use "if" and "else".

if value > 10 {
    println("Large")
}

An "else" branch can be added:

if value > 10 {
    println("Large")
}
else {
    println("Small")
}

Multiple conditions can be chained with "else if":

if value > 100 {
    println("Large")
}
else if value > 10 {
    println("Medium")
}
else {
    println("Small")
}

---

While Loops

Use "while".

let count: int = 0

while count < 10 {
    count += 1
}

---

For Loops

Kir supports "for ... in" loops.

for value in 0..10 {
    println(value)
}

The range operator is "..".

0..10

---

Break

Use "break" to leave a loop.

while true {
    break
}

---

Continue

Use "continue" to skip to the next loop iteration.

for value in 0..10 {
    if value == 5 {
        continue
    }

    println(value)
}

---

Operators

Arithmetic

+
-
*
/
%

Example:

let result = 10 + 5

Comparison

==
!=
<
>
<=
>=

Example:

if age >= 18 {
    println("Adult")
}

Logical

&&
||
!

Example:

if active && ready {
    println("Ready")
}

Bitwise

&
|
^
~

Shift

<<
>>

Assignment

=
+=
-=
*=
/=
%=
&=
|=
^=
<<=
>>=

Example:

value += 10
value <<= 1

---

Operator Precedence

Kir parses expressions through separate precedence levels.

From lower to higher precedence:

||
&&
|
^
&
== !=
< > <= >=
<< >>
+ -
* / %
unary operators
postfix operations

Postfix operations include:

function calls
indexing
member access
class-qualified method expressions

---

Function Calls

Normal calls use parentheses:

printValue(123)

Calls can contain multiple arguments:

add(10, 20)

Generic calls can specify type arguments:

identity<int>(123)

---

Member Access

Use "." to access fields and methods.

player.name

player.reset()

---

Indexing

Use "[]" to access an array element.

let value = numbers[2]

---

"println"

"println" is a built-in language construct for printing values.

println("Hello")

It can also print expressions:

println(10 + 20)

Multiple arguments are supported:

println("Value:", value)

---

Expressions

Expressions can contain:

- literals
- identifiers
- function calls
- generic function calls
- object creation
- array literals
- array indexing
- member access
- unary operators
- binary operators
- ranges

Examples:

10 + 20
value * 2
player.name
numbers[0]
identity<int>(123)
new Player("Alex")
0..10

---

Object Creation

Use "new" with a class name and constructor arguments:

let player = new Player("Alex")

Generic classes specify type arguments:

let box = new Box<int>(123)

---

Null

"null" represents the absence of a value for nullable types.

let name: string? = null

Nullable values are distinguished from non-nullable values by the "?" type modifier.

---

Boolean Literals

Kir has two boolean literals:

true
false

Example:

let enabled: bool = true

---

Complete Example

pkg example

class Animal {
    let name: string

    Animal(name: string) {
        this.name = name
    }

    fun identify() {
        println(name)
    }
}

class Dog : Animal {
    Dog(name: string) {
        this.name = name
    }

    fun bark() {
        println("Woof!")
    }
}

fun identity<T>(value: T): T {
    return value
}

fun main() {
    # Create an object
    let dog = new Dog("Rex")

    # Call methods
    dog.identify()
    dog.bark()

    # Generic function
    let number = identity<int>(123)
    println(number)

    # Array
    let values: int[] = [1, 2, 3]

    for value in 0..3 {
        println(value)
    }

    # Nullable value
    let name: string? = null

    # Multi-line comment
    #*
    This part is ignored
    by the compiler.
    *#
}

---

Source Structure

A Kir source file can contain the following top-level declarations:

package declaration
import declarations
variable declarations
function declarations
class declarations
enum declarations

A typical file may look like:

pkg myapp

imp myapp/utils

pub let version: string = "0.1.0"

class Example {
    let value: int

    Example(value: int) {
        this.value = value
    }

    fun get(): int {
        return value
    }
}

fun main() {
    let example = new Example(123)
    println(example.get())
}

---

Language Overview

The current Kir language includes:

Feature| Syntax
Variables| "let value = ..."
Explicit types| "let value: int = ..."
Functions| "fun name(...) { ... }"
Return types| "fun name(...): int { ... }"
Classes| "class Name { ... }"
Constructors| "Name(...) { ... }"
Inheritance| "class Dog : Animal"
Fields| "let value: int"
Methods| "fun method() { ... }"
Public declarations| "pub ..."
Generics| "fun identity<T>(...)"
Generic classes| "class Box<T>"
Generic calls| "identity<int>(...)"
Arrays| "int[]"
Array literals| "[1, 2, 3]"
Array indexing| "array[index]"
Array creation| "new int[10]"
Nullable types| "string?"
Packages| "pkg myapp"
Imports| "imp myapp/utils"
Conditions| "if", "else"
Loops| "while", "for ... in"
Ranges| "0..10"
Loop control| "break", "continue"
Enums| "enum Color { ... }"
Object creation| "new Class(...)"
Member access| "object.member"
Comments| "#", "#* ... *#"
Printing| "println(...)"

---

Design Direction

Kir keeps the core language focused on language-level features such as:

- static typing
- functions
- classes
- inheritance
- generics
- arrays
- control flow
- modules
- nullable types
- native interoperability

Higher-level functionality can be provided through the standard library and packages rather than adding every feature directly to the language syntax.