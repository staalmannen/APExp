rule token = parse
  ' ' { token lexbuf }
| ['0'-'9']+ as n { Calc.INT (int_of_string n) }
| '+' { Calc.PLUS } | '*' { Calc.TIMES } | eof { Calc.EOF }
{ let () = print_int (Calc.main token (Lexing.from_string "2 + 3 * 4")); print_newline () }
