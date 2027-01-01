let bad = ref 0
let check name ok = if not ok then begin incr bad; Printf.printf "FAIL %s\n" name end
exception E of int
module M = Map.Make(String)
let rec fib n = if n < 2 then n else fib (n-1) + fib (n-2)
let rec even n = n = 0 || odd (n-1) and odd n = n <> 0 && even (n-1)
(* an int has 31 bits on 386, where a longer literal does not compile *)
let w64 = Sys.word_size = 64
let big = int_of_string
let () =
  check "int size" (Sys.int_size = Sys.word_size - 1);
  check "max_int" (string_of_int max_int = if w64 then "4611686018427387903" else "1073741823");
  check "mul" (20000 * 20000 = 400000000);
  check "mul 64" (not w64 || 2000000 * 2000000 = big "4000000000000");
  check "shift" ((1 lsl 20) asr 18 = 4 && (-1) lsr 1 = max_int);
  check "shift 64" (not w64 || (1 lsl 40) asr 38 = 4);
  check "div" (-700000000 / 7 = -100000000 && -7 mod 3 = -1);
  check "div 64" (not w64 || big "-7000000000000" / 7 = big "-1000000000000");
  check "int64" (Int64.to_string (Int64.shift_left 1L 62) = "4611686018427387904");
  check "int32" (Int32.to_string (Int32.add Int32.max_int 1l) = "-2147483648");
  check "nativeint" (Nativeint.size = Sys.word_size);
  check "printf" (Printf.sprintf "%d %x %s %5.2f %Ld" (-5) 0xfffffff "x" 3.14159 (-9L)
    = "-5 fffffff x  3.14 -9");
  check "float" (float_of_string "0x1.8p1" = 3.0 && string_of_float 1e100 = "1e+100");
  check "float bits" (Int64.bits_of_float 1.0 = 0x3FF0000000000000L);
  check "trunc" (int_of_float 1e9 = 1000000000);
  check "nan" (nan <> nan && compare nan nan = 0);
  check "fib" (fib 24 = 46368);
  check "closures" (even 100000);
  check "exception" (try raise (E 3) with E n -> n = 3);
  check "div by zero" (try ignore (1 / (List.length [] )); false with Division_by_zero -> true);
  check "bounds" (try ignore ([|1|].(List.length [1])); false with Invalid_argument _ -> true);
  check "overflow" (let rec f n = 1 + f (n+1) in try f 0 = 0 with Stack_overflow -> true);
  let h = Hashtbl.create 1 in
  for i = 0 to 20000 do Hashtbl.replace h (string_of_int i) i done;
  check "hashtbl" (Hashtbl.length h = 20001 && Hashtbl.find h "777" = 777);
  check "hash" (Hashtbl.hash "ocaml" = Hashtbl.hash ("oca" ^ "ml"));
  let m = List.fold_left (fun m i -> M.add (string_of_int i) i m) M.empty
    (Array.to_list (Array.init 1000 (fun i -> i))) in
  check "map" (M.cardinal m = 1000 && M.find "999" m = 999);
  let l = ref [] in
  for i = 1 to 300000 do l := (i, float i) :: !l; if i mod 1000 = 0 then l := [] done;
  Gc.full_major (); Gc.compact ();
  check "gc" (!l = [] && M.find "500" m = 500);
  let s = Marshal.to_string (m, [1; min_int; max_int], 2.5) [] in
  let (m', li, f) : int M.t * int list * float = Marshal.from_string s 0 in
  check "marshal" (M.equal (=) m m' && li = [1; min_int; max_int] && f = 2.5);
  check "marshal closure" ((Marshal.from_string (Marshal.to_string ((+) 3) [Marshal.Closures]) 0 : int -> int) 4 = 7);
  check "digest" (Digest.to_hex (Digest.string "abc") = "900150983cd24fb0d6963f7d28e17f72");
  check "sort" (List.sort compare [3;1;2] = [1;2;3]);
  check "scanf" (Scanf.sscanf "12 abc 1.5" "%d %s %f" (fun a b c -> a = 12 && b = "abc" && c = 1.5));
  let o = open_out_bin "t.bin" in
  for i = 0 to 99999 do output_byte o (i land 255) done; close_out o;
  let c = open_in_bin "t.bin" in
  seek_in c 65537;
  check "files" (in_channel_length c = 100000 && input_byte c = 1);
  close_in c; Sys.remove "t.bin";
  check "remove" (not (Sys.file_exists "t.bin"));
  check "command" (Sys.command "exit 3" = 3);
  Printf.printf "%d failures\n" !bad
