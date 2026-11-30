# Classes

Classes define object types that combine fields, constructors, and methods. An object is created with the `new` expression.

This document describes the class syntax and behavior currently represented by the Kir compiler.

## Declaring a Class

Use `class` to declare a class.

```kir
class Player {
    Player() {}
}
```

A class is private by default. Add `pub` before `class` to make the class public:

```kir
pub class Player {
    pub Player() {}
}
```

A public class can be referenced from another module when it is imported and its visibility rules allow access.

## Creating Objects

Use `new` followed by the class name and constructor arguments.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int = 100

    pub Player() {}
}

fun main() {
    let player: Player = new Player()
    println(player.health)
}
```

Output:

```text
100
```

The result of `new Player()` is an object whose type is `Player`.

A constructor must be declared explicitly. The compiler does not synthesize a default constructor for a class that has no constructor declaration.

## Constructors

A constructor has the same name as its class. It can accept typed parameters and initialize fields through `this`.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int

    pub Player(health: int) {
        this.health = health
    }
}

fun main() {
    let player: Player = new Player(75)
    println(player.health)
}
```

Output:

```text
75
```

`this` refers to the current object.

### Constructor Visibility

A constructor is private by default. Put `pub` before the constructor name to make it public.

```kir
pub class Player {
    Player() {}
}
```

The constructor above is private. Code outside the class cannot call it.

```kir
pub class Player {
    pub Player() {}
}
```

The constructor above is public and can be called from code that can access the class.

This distinction matters when creating objects with `new`: the selected constructor must be accessible from the call site.

### Constructor Parameters and Overloads

Constructor parameters use the `name: Type` form.

```kir
pub class Point {
    pub let x: int
    pub let y: int

    pub Point(x: int, y: int) {
        this.x = x
        this.y = y
    }
}
```

A class can declare multiple constructors with different parameter lists. The compiler selects a matching constructor based on the arguments passed to `new`.

```kir
pub class Message {
    pub let text: string

    pub Message() {
        this.text = ""
    }

    pub Message(text: string) {
        this.text = text
    }
}
```

## Fields

Fields store data in an object. Declare a field with `let`.

A field can have an explicit type and an optional initializer. If the type is omitted, an initializer is required so that the compiler can infer the field type.

```kir
pub class Player {
    pub let health: int = 100
    pub let name: string = "Player"
    pub let speed = 5

    pub Player() {}
}
```

Fields are mutable: their values can be assigned after object creation, provided the assignment has a compatible type.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int = 100

    pub Player() {}
}

fun main() {
    let player: Player = new Player()

    player.health = 50
    println(player.health)
}
```

Output:

```text
50
```

### Field Visibility

In the current class parser, field declarations inside a class are accepted with the `pub` modifier:

```kir
pub class Player {
    pub let health: int = 100

    pub Player() {}
}
```

Do not omit `pub` from a field declaration in the current compiler grammar.

## Methods

Methods are functions declared inside a class. A method can read and modify the object's fields and can return a value.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int = 100

    pub Player() {}

    pub fun damage(amount: int) {
        this.health = this.health - amount
    }

    pub fun getHealth(): int {
        return this.health
    }
}

fun main() {
    let player: Player = new Player()

    player.damage(25)
    println(player.getHealth())
}
```

Output:

```text
75
```

Declare a method with `fun`. Parameters use `name: Type`, and the return type follows the parameter list after `:`.

A method without an explicit return type does not declare a return value.

### Method Visibility

In the current class parser, methods inside a class are accepted with the `pub` modifier:

```kir
pub class Player {
    pub Player() {}

    pub fun getHealth(): int {
        return 100
    }
}
```

Do not omit `pub` from a method declaration in the current compiler grammar.

## Inheritance

A class can inherit from one base class. Write `:` followed by the base class name.

```kir
imp "kir/io/println"

pub class Animal {
    pub Animal() {}

    pub fun speak() {
        println("Animal sound")
    }
}

pub class Dog: Animal {
    pub Dog() {}

    pub fun bark() {
        println("Woof!")
    }
}

fun main() {
    let dog: Dog = new Dog()

    dog.speak()
    dog.bark()
}
```

`Dog` inherits the accessible methods of `Animal`. The compiler resolves inherited methods through the base-class chain.

Kir supports single inheritance: a class declaration names at most one base class.

The compiler checks the class hierarchy and rejects a class that inherits from itself or participates in an inheritance cycle.

## Generic Classes

A class can declare generic type parameters after its name.

```kir
imp "kir/io/println"

pub class Box<T> {
    pub let value: T

    pub Box(value: T) {
        this.value = value
    }

    pub fun getValue(): T {
        return this.value
    }
}

fun main() {
    let box: Box<int> = new Box<int>(42)
    println(box.getValue())
}
```

Output:

```text
42
```

`T` is a generic type parameter. `Box<int>` is the class instantiated with `int` as its type argument.

The number of supplied type arguments must match the number of generic parameters declared by the class.

## Methods with Generic Parameters

Methods can declare their own generic parameters.

```kir
pub class Converter {
    pub Converter() {}

    pub fun identity<T>(value: T): T {
        return value
    }
}
```

The method's generic parameter is declared after the method name and is separate from any generic parameters declared by the class.

## The `this` Expression

Use `this` inside a class method or constructor to refer to the current object.

```kir
pub class Counter {
    pub let value: int = 0

    pub Counter() {}

    pub fun increment() {
        this.value = this.value + 1
    }
}
```

It is useful when a parameter or local name is the same as a field name, and when explicitly accessing the current object's members.

## Class Visibility and Member Access

Visibility is controlled with `pub`.

- A class is private by default; `pub class` makes it public.
- A constructor is private by default; `pub` makes it public.
- Fields and methods are declared with `pub` in the current class parser.
- Private constructors can be called only from the declaring class context.
- Public members can be accessed when the class itself is accessible.

Visibility is checked by the compiler. A declaration being present in source code does not automatically make it accessible from every module.

## Current Implementation Boundaries

The following points are important when writing class code for the current compiler:

- A class must declare a constructor; no implicit zero-argument constructor is generated.
- Class inheritance is single inheritance.
- The class parser currently accepts class fields and methods in `pub` form. Private field/method declaration syntax is not accepted by the current parser.
- Class inheritance syntax names a base class directly; generic base-class syntax is not part of the class declaration grammar shown by the current parser.
- Do not assume that features such as interfaces, abstract classes, `override`, `final`, static members, or nested classes are supported by this class syntax.

## Complete Example

```kir
imp "kir/io/println"

pub class Player {
    pub let name: string
    pub let health: int

    pub Player(name: string, health: int) {
        this.name = name
        this.health = health
    }

    pub fun takeDamage(amount: int) {
        this.health = this.health - amount
    }

    pub fun isAlive(): bool {
        return this.health > 0
    }
}

fun main() {
    let player: Player = new Player("Alex", 100)

    println(player.name)
    println(player.health)

    player.takeDamage(30)

    println(player.health)
    println(player.isAlive())
}
```

Output:

```text
Alex
100
70
true
```

This example declares a public class, initializes its fields through a public constructor, modifies its state through a method, and reads the resulting values.
