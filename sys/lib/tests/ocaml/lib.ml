let () =
  let r = Str.regexp "\\([a-z]+\\)=\\([0-9]+\\)" in
  let ok = Str.string_match r "abc=42" 0 && Str.matched_group 2 "abc=42" = "42" in
  Printf.printf "str %b\n%!" ok;
  let (a, b) = Unix.pipe () in
  match Unix.fork () with
  | 0 -> ignore (Unix.write_substring b "child" 0 5); exit 7
  | pid ->
    Unix.close b;
    let buf = Bytes.create 10 in
    let n = Unix.read a buf 0 10 in
    let (p, st) = Unix.waitpid [] pid in
    Printf.printf "unix %s %b\n" (Bytes.sub_string buf 0 n) (p = pid && st = Unix.WEXITED 7);
    let st = Unix.stat "lib.ml" in
    Printf.printf "stat %b\n" (st.Unix.st_kind = Unix.S_REG && st.Unix.st_size > 100);
    Printf.printf "enoent %b\n"
      (try ignore (Unix.stat "nothere"); false with Unix.Unix_error (Unix.ENOENT, _, _) -> true)
