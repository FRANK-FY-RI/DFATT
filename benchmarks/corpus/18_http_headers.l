%option noyywrap
%%
"GET"                     { }
"POST"                    { }
"PUT"                     { }
"DELETE"                  { }
"PATCH"                   { }
"HEAD"                    { }
"OPTIONS"                 { }
"HTTP/"[0-9]\.[0-9]       { }
"Content-Type"            { }
"Content-Length"          { }
"Authorization"           { }
"Cache-Control"           { }
"Accept-Encoding"         { }
"User-Agent"              { }
"Transfer-Encoding"       { }
"Connection"              { }
[0-9]{3}                  { }
[A-Za-z0-9._~:/?#\[\]@!$&'()*+,;=-]+ { }
[ \t\r\n]+                { }
%%
