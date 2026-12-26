%option noyywrap
%%
"SELECT"                  { }
"FROM"                    { }
"WHERE"                   { }
"INSERT"                  { }
"INTO"                    { }
"VALUES"                  { }
"UPDATE"                  { }
"DELETE"                  { }
"CREATE"                  { }
"TABLE"                   { }
"INDEX"                   { }
"INNER"                   { }
"OUTER"                   { }
"LEFT"                    { }
"RIGHT"                   { }
"JOIN"                    { }
"GROUP"                   { }
"ORDER"                   { }
"HAVING"                  { }
"LIMIT"                   { }
"OFFSET"                  { }
"DISTINCT"                { }
"UNION"                   { }
"EXCEPT"                  { }
"INTERSECT"               { }
"PRIMARY"                 { }
"FOREIGN"                 { }
"REFERENCES"              { }
"CONSTRAINT"              { }
"DEFAULT"                 { }
[A-Za-z_][A-Za-z0-9_]*    { }
[0-9]+                    { }
"<>"|"<="|">="|"="|"<"|">" { }
[ \t\r\n]+                { }
%%
