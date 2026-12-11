%option noyywrap

ws [ \n\t]
digit [0-9]
number {digit}+
letter [A-Za-z_]
word {letter}+
identifier {letter}({letter}|{digit})*

%%
{ws} {}
; {}
({identifier}{ws}*)+"["{number}"]"{ws}*"="{ws}*"{"{ws}*{number}({ws}*","{ws}*{number})*{ws}*"}" { printf("%s;\n", yytext); }
. {}
%%


int main() { yylex(); }
