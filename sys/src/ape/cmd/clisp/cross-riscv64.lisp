; Loaded before each file that another machine's clisp compiles for riscv64
; (mkfile.runtime, base-cross).  The limits are those of amd64.

; the native build compiles with an image that has no locked packages yet
(setf (ext:package-lock custom:*system-package-list*) nil)
