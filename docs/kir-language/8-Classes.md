# Classes

Classes allow you to combine data and functions into a single type.

In Kir, a class can contain fields, constructors, and methods. You can create objects from a class using the `new` keyword.

## Declaring a Class

Use the `class` keyword to declare a class.

```kir
class Player {
    let health: int = 100

    Player() {}
}
```

This declares a class named `Player` with a field named `health`.

A class defines the structure and behavior of its objects.

By default, a class has private visibility. Use `pub` to make it accessible outside its package.

```kir
pub class Player {
    Player() {}
}
```

## Creating Objects

Use the `new` keyword to create an object from a class.

```kir
imp "kir/io/println"

class Player {
    let health: int = 100

    Player() {}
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

The expression `new Player()` creates a new `Player` object.

You can store the object in a variable and access its fields using the dot operator (`.`).

## Fields

Fields store data inside objects.

Declare a field using `let`. A field can have an explicit type or use type inference.

```kir
class Player {
    let health: int = 100
    let name: string = "Player"
    let speed = 5

    Player() {}
}
```

In this example, the class contains three fields:

- `health` stores an integer.
- `name` stores a string.
- `speed` uses type inference.

Fields are mutable by default. You can change their values through an object.

```kir
imp "kir/io/println"

class Player {
    let health: int = 100

    Player() {}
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

## Constructors

Constructors initialize objects when they are created.

A constructor uses the same name as its class and can accept parameters.

```kir
imp "kir/io/println"

class Player {
    let health: int

    Player(health: int) {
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

The constructor receives `75` and assigns it to the object's `health` field.

The `this` keyword refers to the current object.

A constructor without parameters can be declared using an empty parameter list:

```kir
class Player {
    Player() {}
}
```

If a class has no explicitly declared constructors, Kir generates a default constructor without parameters.

## Methods

Methods are functions declared inside a class. They can access the fields of an object and perform operations on its data.

```kir
imp "kir/io/println"

class Player {
    let health: int = 100

    Player() {}

    fun damage(amount: int) {
        this.health = this.health - amount
    }
}

fun main() {
    let player: Player = new Player()

    player.damage(25)

    println(player.health)
}
```

Output:

```text
75
```

The method `damage` subtracts the specified amount from the player's health.

Call a method using the object name, a dot, and the method name.

## Returning Values from Methods

Methods can return values using `return`.

```kir
imp "kir/io/println"

class Calculator {
    Calculator() {}

    fun add(a: int, b: int): int {
        return a + b
    }
}

fun main() {
    let calculator: Calculator = new Calculator()

    let result: int = calculator.add(10, 5)

    println(result)
}
```

Output:

```text
15
```

The return type is declared after the parameter list using `:`.

## Public Members

Class fields and methods have private visibility by default.

Use `pub` to make a field or method public.

```kir
imp "kir/io/println"

class Player {
    pub let health: int = 100

    Player() {}

    pub fun getHealth(): int {
        return this.health
    }
}

fun main() {
    let player: Player = new Player()

    println(player.health)
    println(player.getHealth())
}
```

Output:

```text
100
100
```

The `pub` modifier allows members to be accessed outside their declaring class, subject to the language's visibility rules.

## Inheritance

Inheritance allows a class to extend another class.

Use `:` followed by the base class name to declare inheritance.

```kir
imp "kir/io/println"

class Animal {
    Animal() {}

    pub fun speak() {
        println("Animal sound")
    }
}

class Dog: Animal {
    Dog() {}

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

Output:

```text
Animal sound
Woof!
```

The `Dog` class extends `Animal` and can use its inherited methods.

Kir supports single inheritance: a class can have one base class.

## Generic Classes

Generic classes allow you to use type parameters when defining a class.

Declare generic parameters inside angle brackets (`<` and `>`).

```kir
imp "kir/io/println"

class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun getValue(): T {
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

The type parameter `T` represents a type supplied when the class is used.

Here, `Box<int>` stores an integer.

Generic classes can be useful when implementing reusable data structures and utilities.

## Complete Example

This example combines fields, constructors, methods, and object creation.

```kir
imp "kir/io/println"

class Player {
    pub let name: string
    pub let health: int

    Player(name: string, health: int) {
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
    let player: Player = new Player("Steve", 100)

    println(player.name)
    println(player.health)

    player.takeDamage(30)

    println(player.health)
    println(player.isAlive())
}
```

Output:

```text
Steve
100
70
true
```

The program creates a player, displays its initial state, applies damage, and checks whether the player is still alive.

## That's It!

Classes let you combine data and behavior into reusable types.

- Use `class` to declare a class.
- Use `pub class` to expose a class outside its package.
- Use `let` to declare fields.
- Use constructors to initialize objects.
- Use methods to define object behavior.
- Use `new` to create objects.
- Use `this` to refer to the current object.
- Use `pub` to expose fields and methods.
- Use `:` to declare inheritance.
- Use generic parameters to create reusable classes.