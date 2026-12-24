; chicken-test: does a compiled Scheme program work, and the interpreter?
;
;	csc chicken-test.scm && ./chicken-test		(exits with the failures)
;	csi -s chicken-test.scm
;
; Every one of these programs used to end in a fault or an endless loop.
; Chicken allocates on the C stack and collects when alloca(0) says that it
; is full, so it needs an alloca that is stack; and a program needs to see
; the same C_word in chicken.h as the library was built with.
; `gc' and `deep' are the ones that fill the stack many times over.

(import (chicken bitwise) (chicken format) (chicken sort) (chicken string)
	(chicken irregex) (chicken process-context) (chicken condition)
	(chicken port) (chicken io) (chicken file))

(define failures 0)
(define (check name got want)
  (cond ((equal? got want) (print "PASS " name))
	(else (set! failures (+ failures 1))
	      (printf "FAIL ~a: got ~s, not ~s~%" name got want))))

(define (fib n) (if (< n 2) n (+ (fib (- n 1)) (fib (- n 2)))))
(check "calls" (fib 22) 17711)

(define (count n step)
  (let loop ((i 0) (l '())) (if (= i n) l (loop (+ i 1) (cons (* i step) l)))))
(check "gc" (let loop ((k 0) (s 0))
	      (if (= k 20) s (loop (+ k 1) (+ s (length (count 20000 k))))))
       400000)
(define (sum l) (if (null? l) 0 (+ (car l) (sum (cdr l)))))
(check "deep" (sum (count 100000 1)) 4999950000)

(check "sort" (sort '(3 1 2) <) '(1 2 3))
(check "bignum" (expt 2 100) 1267650600228229401496703205376)
(check "ratio" (+ 1/3 1/6) 1/2)
(check "flonum" (number->string (exact->inexact 1/4)) "0.25")
(check "word size" (bitwise-and 4294967296 -1) 4294967296)
(check "call/cc" (call/cc (lambda (k) (+ 1 (k 42)))) 42)
(check "strings" (string-intersperse (map symbol->string '(a b c)) "-") "a-b-c")
(check "irregex" (irregex-replace/all "[aeiou]" "hello world" "*") "h*ll* w*rld")
(define-syntax swap!
  (syntax-rules () ((_ a b) (let ((t a)) (set! a b) (set! b t)))))
(check "macro" (let ((x 1) (y 2)) (swap! x y) (list x y)) '(2 1))
(check "format" (sprintf "~a ~s" 'x (list "q" #\a 1.5)) "x (\"q\" #\\a 1.5)")
(check "exception" (handle-exceptions e 'caught (vector-ref (vector 1) 5)) 'caught)
(check "files"
       (begin
	 (with-output-to-file "/tmp/chicken-test.tmp" (lambda () (print "one") (print "two")))
	 (let ((l (with-input-from-file "/tmp/chicken-test.tmp" read-lines)))
	   (delete-file "/tmp/chicken-test.tmp")
	   l))
       '("one" "two"))

(printf "~a failures~%" failures)
(exit failures)
