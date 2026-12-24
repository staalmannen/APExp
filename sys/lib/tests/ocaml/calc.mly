%token <int> INT
%token PLUS TIMES EOF
%left PLUS
%left TIMES
%start main
%type <int> main
%%
main: e EOF { $1 };
e: INT { $1 } | e PLUS e { $1 + $3 } | e TIMES e { $1 * $3 };
