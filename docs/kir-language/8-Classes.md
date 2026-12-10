# Classes

A class declares an object type. It can contain fields, constructors, and methods. Create an instance with `new`.

## Declaring a class

```kir
class Player {
    Player() {}
}
```

A class is private by default. Use `pub` when it needs to be accessible from another module:

```kir
pub class Player {
    pub Player() {}
}
```

## Creating objects

Use `new`, followed by the class name and constructor arguments.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int = 100

    pub Player() {}
}

fun main() {
    let player = new Player()
    println(player.health)
}
```

A class must declare a constructor. The compiler does not generate an implicit default constructor.

## Constructors

A constructor has the same name as its class. Its parameters use the usual `name: Type` syntax. Use `this` to refer to the object being initialized.

```kir
pub class Player {
    pub let health: int

    pub Player(health: int) {
        this.health = health
    }
}
```

A class can have more than one constructor, provided their parameter signatures are distinguishable.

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

### Constructor visibility

Constructors are private by default. Add `pub` before the constructor name to allow calls from outside the declaring class context.

```kir
pub class Player {
    Player() {}
}
```

The constructor in this example is private, even though the class is public.

```kir
pub class PublicPlayer {
    pub PublicPlayer() {}
}
```

Here the constructor is public. The selected constructor must be accessible at the location where `new` is used.

## Fields

Declare a field with `let`. A field can have an explicit type and an optional initializer. If the type is omitted, the initializer must provide enough information for type inference.

```kir
pub class Player {
    let health: int = 100
    pub let name: string = "Player"
    let speed = 5

    pub Player() {}
}
```

Fields can be assigned after object creation when the assignment is type-compatible and the field is accessible.

```kir
imp "kir/io/println"

pub class Player {
    pub let health: int = 100

    pub Player() {}
}

fun main() {
    let player = new Player()
    player.health = 50
    println(player.health)
}
```

### Field visibility

Fields are private by default. Put `pub` before `let` when other code needs to access a field.

```kir
pub class Player {
    let internalId: int = 1
    pub let health: int = 100

    pub Player() {}
}
```

Both forms are accepted by the class parser. The first field is private; the second is public.

## Methods

Methods are functions declared inside a class. They can read or update fields and can return values.

```kir
imp "kir/io/println"

pub class Player {
    let health: int = 100

    pub Player() {}

    fun damage(amount: int) {
        this.health = this.health - amount
    }

    pub fun getHealth(): int {
        return this.health
    }
}

fun main() {
    let player = new Player()
    player.damage(25)
    println(player.getHealth())
}
```

Methods are private by default. Add `pub` to expose a method to code that can access the class.

A method can declare its own generic parameters:

```kir
pub class Converter {
    pub Converter() {}

    pub fun identity<T>(value: T): T {
        return value
    }
}
```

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
    let dog = new Dog()
    dog.speak()
    dog.bark()
}
```

The compiler resolves inherited members through the base-class chain. Kir supports single inheritance; a class declaration names at most one base class.

The compiler rejects inheritance cycles, including a class inheriting from itself.

## Generic classes

A class can declare type parameters after its name.

```kir
pub class Box<T> {
    let value: T

    pub Box(value: T) {
        this.value = value
    }

    pub fun getValue(): T {
        return this.value
    }
}
```

When creating an instance, provide the required type arguments:

```kir
let box = new Box<int>(42)
```

The compiler checks the supplied type arguments and uses them when checking the class's fields, constructor parameters, and methods.

## The `this` expression

Inside a constructor or method, `this` refers to the current object.

```kir
pub class Counter {
    pub let value: int = 0

    pub Counter() {}

    pub fun increment() {
        this.value = this.value + 1
    }
}
```

Use `this.field` when you want to make it clear that you are accessing a member of the current object.

## Current limitations

- A class must declare its constructor; no implicit zero-argument constructor is generated.
- Only single inheritance is supported.
- The class declaration syntax names a base class directly. Generic base-class syntax is not part of the current grammar.
- This class syntax does not declare interfaces, abstract classes, static members, or nested classes.
- Do not assume that `override` or `final` modifiers are supported.

Visibility is checked by the compiler. A public member is not accessible if its containing class is itself inaccessible.
