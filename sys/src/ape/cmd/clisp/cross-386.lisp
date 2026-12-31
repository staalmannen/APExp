; Loaded before each file that another machine's clisp compiles for 386
; (mkfile.runtime, base-cross).

; the native build compiles with an image that has no locked packages yet
(setf (ext:package-lock custom:*system-package-list*) nil)

; what the compiler folds into a .fas and is different on 386
(sys::%proclaim-constant 'array-dimension-limit 16777215)
(sys::%proclaim-constant 'array-total-size-limit 16777215)
