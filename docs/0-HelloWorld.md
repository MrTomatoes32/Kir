# Hello World

Writing hello world is pretty simple. First, you need to import print `imp "kir/io/print"` and write the code something like this:

```
imp "kir/io/print"

fun main() {
    print("hello")
}
```

or

```
imp "kir/io/print" as p

fun main() {
    p.print("hello")
}
```

but this is no longer necessary