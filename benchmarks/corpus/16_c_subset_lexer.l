%option noyywrap
%%
"auto"                    { }
"break"                   { }
"case"                    { }
"char"                    { }
"const"                   { }
"continue"                { }
"default"                 { }
"do"                      { }
"double"                  { }
"else"                    { }
"enum"                    { }
"extern"                  { }
"float"                   { }
"for"                     { }
"if"                      { }
"int"                     { }
"long"                    { }
"return"                  { }
"sizeof"                  { }
"static"                  { }
"struct"                  { }
"switch"                  { }
"typedef"                 { }
"void"                    { }
"while"                   { }
0[xX][0-9a-fA-F]+         { }
[0-9]+\.[0-9]+([eE][+-]?[0-9]+)? { }
[0-9]+                    { }
[a-zA-Z_][a-zA-Z0-9_]*    { }
"=="|"!="|"<="|">="|"&&"|"||"|"->"|"<<"|">>"|"++"|"--"|"+="|"-=" { }
"//".*                    { }
[ \t\r\n]+                { }
%%
