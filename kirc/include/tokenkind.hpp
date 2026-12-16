#pragma once

enum class TokenKind {
    Let,              // let
    Const,            // const

    Pkg,              // pkg
    Imp,              // imp
    Pub,              // pub
    Extern,           // extern

    Fun,              // fun
    Async,            // async
    Await,            // await
    Return,           // return
    Throw,            // throw

    Class,             // class
    Enum,              // enum
    Type,              // type
    New,               // new
    This,              // this

    Byte,              // byte
    UByte,             // ubyte
    Short,             // short
    UShort,            // ushort
    Int,               // int
    UInt,              // uint
    Long,              // long
    ULong,             // ulong
    Size,               // size
    USize,              // usize

    Float,             // float
    String,            // string
    Bool,              // bool
    Char,              // char

    Null,              // null

    True,              // true
    False,             // false

    If,                // if
    Else,              // else
    While,             // while
    For,               // for
    Is,                // is
    In,                // in
    Break,             // break
    Continue,          // continue

    Try,               // try
    Catch,             // catch
    Finally,           // finally

    Identifier,        // variable, function, or other name

    LParen,            // (
    RParen,            // )
    LBracket,          // [
    RBracket,          // ]
    LBrace,            // {
    RBrace,            // }

    Comma,              // ,
    Dot,                // .
    Ellipsis,           // ...
    Colon,              // :
    Question,           // ?
    Range,              // ..
    Eq,                 // =

    EqEq,               // ==
    Not,                // !
    NotEq,              // !=

    Less,               // <
    Greater,            // >
    LessEq,             // <=
    GreaterEq,           // >=

    Plus,               // +
    PlusPlus,           // ++
    Minus,              // -
    MinusMinus,         // --
    Star,               // *
    Slash,              // /
    Percent,             // %

    PlusEq,             // +=
    MinusEq,            // -=
    StarEq,              // *=
    SlashEq,             // /=
    PercentEq,           // %=

    BitAndEq,            // &=
    BitOrEq,             // |=
    BitXorEq,            // ^=
    ShiftLeftEq,         // <<=
    ShiftRightEq,        // >>=

    Ampersand,           // &
    Caret,                // ^
    Pipe,                 // |
    Tilde,                // ~

    ShiftLeft,            // <<
    ShiftRight,           // >>

    AndAnd,               // &&
    OrOr,                 // ||

    IntegerLiteral,      // integer value: 123(int)
    FloatLiteral,        // float value: 5.0f or 5.0
    StringLiteral,       // string value: "Hello"
    CharLiteral           // char value: 'A'
};