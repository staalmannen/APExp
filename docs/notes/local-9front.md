# 9front beside the tree, on Linux

`sys/lib/tests/local9front/lab` runs 9front's own binaries on a Linux
machine, with APExp built and tested inside, so that a change in libap or in
the compilers can be tried in seconds. There is no 9front kernel in it:
[linux-abiemu](https://github.com/staalmannen/linux-abiemu) teaches a Linux
kernel the Plan 9 system calls and file servers (/proc, /env, /net, /srv,
/fd, /dev/draw), and QEMU carries that kernel, since it needs modules. KVM
is used where there is one; without it (TCG) everything below still works,
at a fifth to a tenth of the speed.

```sh
cd sys/lib/tests/local9front
./lab setup			# as root, on Ubuntu: packages, modules, image
./lab start
echo 'cd /sys/src; mkdir -p /amd64/lib/ape; mk libs' | ./lab rc 600
./lab build all			# mk install; follow the log it names
```

Then, for each change:

```sh
./lab lib string stdio		# sync, rebuild those directories of libap
./lab test select-test umask-test
echo 'cd ../../src/cmd; @{cd cc; mk install}; cd 6c; mk install' | ./lab ap 100
```

`LAB` (default `~/lab`) holds the image, the logs and `share`, which the
guest sees as `/host`. `PORT=2223 DISK=disk2.img MEM=2500 SMP=2 ./lab start`
gives a second guest: one to build in and one to test in.

## What to know

- **`mk` does not know that a header or the compiler has changed.** Remove
  the objects: `echo 'rm -f /r/usr/glenda/APExp/sys/src/ape/lib/ap/math/*.6' |
  ./lab sh`.
- `./lab sh` is the Linux side, with the Plan 9 root at `/r`. Linux's tools
  see the same processes: `ps`, `/proc/N/stack`, and tracefs for the
  scheduler and signals.
- `acid` works on a live process: `echo 'lstk()' | acid -q PID` in `lab rc`.
- A bare `=` is a syntax error in rc even after `echo`, and `"` quotes
  nothing. Scripts for `lab rc` are rc.
- Compilers can be tried sooner still, without 9front:
  `sys/lib/tests/hostkencc`. Its `long` is 64 bits, though, so it can not
  show a value cut to 32.
- An odd result can be linux-abiemu's fault. Its tests are in `tests/`, and
  the 9front sources are in the image at `/sys/src/9`, to compare with.

## Where it differs from the real thing

- The session is root, so permissions do not refuse anything (`rename-test`
  has 2 failures for that reason).
- `/net/ipselftab` is missing.
- A signal that kills the process shows as a Linux signal in the kernel log
  as well as a note.

File permissions count, although everything runs as root there: `nodac` drops
the two capabilities that let root ignore them. (Without it Tcl's `fCmd`
tests of "permission denied" fail, and bash's `redir12`.)

## What it found the first time

In linux-abiemu: /env groups were not copied as rfork asks; `/fd/N` could
not be created on; unions made by `mount -b`; `Dir.type`; `bind` and closing
in /net; replacing a running program; a fork next to `segattach`ed memory;
and a note lost its trailing space, so that go's `go: exit ` killed nobody
and `go install` never ended. Later: `fd2path` gave a union's name for a file
in it, so `cp file /bin` failed; no `/proc/N/noteid`;
stacks of 8 MB where Plan 9 has 16; `OEXEC` did not ask for execute permission,
which is APE's `access(f, X_OK)`; `ORCLOSE` did nothing, so APE's
`access(dir, W_OK)` left an `_AcChAcK` file in every directory it looked at; and
`announce *` was IPv4 only; and `noted(NSAVE)`/`noted(NRSTR)` were missing, so
every signal handler of APE ran and then the interrupted function returned at
once, half done. All are on its branch `apexp-findings`.

Later again: a union on a directory that is itself reached through a union
deadlocked in a copied namespace, which `mk install` at the root does the second
time it runs `mount-include`; and a read of `/dev/mouse` before anything had
opened `/dev/draw` was a kernel oops. A pipe held about 100 kB, not 256, so Tcl's
`io.test` could stop with parent and child both writing.

**Still different from 9front**: `ratrace` does not work (it prints
`= file does not exist` and hangs), so use `acid` on the pid; and Linux chooses
the TCP ports, so a client can, rarely, connect to itself.

In APExp: see `docs/notes/0.7-log.md`, *Closed from the 0.6 inventory*.

## Build as the user builds

`lab rc` and `lab ap` bind APExp's commands BEFORE 9front's, as `apexp-sh` does.
`mk install` in a plain `term%` window binds them AFTER, so there `sed`, `awk`,
`cp`, `grep` are 9front's own, and every full build made only in the lab's way
missed what that breaks. To 9front's `sed`, `\(` is a literal bracket and `\|` a
literal bar: `autotools/build.sh` found no version number, and `eccp` would have
left out every static constructor without a word. So: in a recipe, or in a script
that a recipe runs, no `\(` for `sed`; take `awk`, or put
`$cputype/bin/ape` first in `PATH`, as `build.sh` does. The last test of a release
is `mk distclean; mk install` with nothing bound but what the mkfile binds.

A build from a plain window found three things that no build in `apexp-sh` had:
GNU `sed` syntax in autotools' `build.sh` and in `eccp`, and `mkdir -p` in every
compile of php, which 9front's fails when another process makes the directory at
the same moment.

## Graphics

linux-abiemu's p9draw serves `/dev/draw` on the emulated card, so rio runs:
boot with `vga=0x318` (1024x768, 24 bits), start `rio` with a script for its
first window, and copy `/dev/fb0` out of the guest (BGR, 3072 bytes a line) to
see it. QEMU's own screendump is black. That is how xfile was debugged.

Two things the emulation got wrong before, fixed there: a thin line of (2,1)
never ended, in the kernel, which `XDrawArc` found; and **a process whose pid had been used
before could be given the old one's exit message**. The second made php's suite
report a hundred kills that were none, once the pids had gone round 32768; a
long run should also raise `kernel.pid_max`.

## arm64

linux-abiemu runs arm64 Plan 9 programs on an arm64 Linux kernel, and QEMU emulates
that one on a PC: `qemu-system-aarch64 -M virt -cpu cortex-a72`, Ubuntu's arm64 kernel,
and linux-abiemu's modules compiled with `aarch64-linux-gnu-gcc` against that kernel's
headers. The disk is the same as for amd64. 9front's own arm64 programs come from
`objtype=arm64 mk install` in `/sys/src` of the amd64 guest.

So two guests: the amd64 one compiles (`objtype=arm64 mk install` in APExp, or `pcc` with
the binds of `apexp-sh`), a tar goes over, the arm64 one runs it. The emulation is slow,
but the C tests take only a minute.

**Compare the output of the tools with amd64's, byte for byte.** `bash`, `sed`, `sort` and
all C tests worked while some of the bytes that `xz` wrote were wrong. Its own reader said
"corrupt", but only a comparison told where.

**riscv64 is the same** with `qemu-system-riscv64 -M virt`, Ubuntu 24.04's riscv64 kernel
6.17.0-35 (not a later one) and `riscv64-linux-gnu-gcc`. 9front has no riscv64 programs:
run `sys/src/riscv64/setup` in the amd64 guest first, then `objtype=riscv64 mk` as above.

## Bell Labs' Plan 9

Two ways, and both are needed: the emulation compiles fast, the real kernel answers what
that kernel has.

1. **Their files, on linux-abiemu.** Cross-build Labs' `sys/src` for 386 in the 9front guest
   (`0intro/plan9` has no binaries), then enter a namespace of nothing but that tree:

       L=/usr/glenda/l9
       bind /dev $L/dev; bind /proc $L/proc; bind /net $L/net; bind '#e' $L/env; bind '#d' $L/fd
       bind $L/386/bin $L/bin; bind -a $L/rc/bin $L/bin
       bind $L /

   The last line needs a linux-abiemu from 2026-12-30 on. APExp's `mk install` in there
   uses their compiler, `mk`, `rc` and `awk` and no file of 9front's.

2. **Their kernel, in QEMU.** `mk 'CONF=pce'` in `sys/src/9/pc` (a copy of `pcf` that boots from
   `tcp` only), and then `sys/lib/tests/local9front/labs-boot 9pce ROOT u9fs`, where the last
   is their own `sys/src/cmd/unix/u9fs`, compiled here with
   `gcc -fcommon -DBit5=2 -DRunemax=0x10FFFF`. The script says what the traps were.
   Without `-vga none` the BIOS did not get past the video ROM.
   Copy `adm/timezone/GMT` over `adm/timezone/local`: otherwise the machine is hours ahead
   of its file server, a touched file lies in the future, and `make` runs for ever.

   `u9fs` runs as root here: tests of "permission denied" fail for that reason.

## 9front's own arm64 kernel

`sys/src/9/arm64` is made for QEMU. In the amd64 guest: `chmod +x` its scripts (`port/mk*`, lost in
the copy from git), then `cd /sys/src/9/arm64; objtype=arm64 mk` takes less than a minute. Then

    sys/lib/tests/local9front/arm64-boot 9qemu.u ROOT u9fs

`ROOT` is `/arm64 /rc /lib /cfg /cron /adm /sys/lib /sys/include` and APExp's
`arm64 rc mount-include sys/lib sys/include` in `usr/glenda/APExp`, with empty `bin dev env fd mnt n net
net.alt proc root srv shr tmp` and the directories in `mnt`. `u9fs` is the Labs' (above).

**What linux-abiemu and this kernel answer differently** (2027-01-01): in APExp's C and C++ tests,
perl, php's quick test, chicken, clisp, ocaml and the rest, one thing, and it is the kernel's:

**A new listener can be hung up by an old connection (9front's `ip/tcp.c`).** Two ends of a
connection on one machine are spliced (`tcb->bypass`). When an end closes, `tcpclose()` does
`qhangup(tcb->bypass->rq)`. If the other end was closed before, its `Conv` may be in use again, for a
listener say, which then says `listen hungup`; an `accept()` of APE gives EINVAL. `tcpbypass()` checks
that the other still points back, `tcpclose()` does not:

    if(tcb->bypass != nil){
    	/* the other may be closed and in use again */
    	if(((Tcpctl*)tcb->bypass->ptcl)->bypass == c)
    		qhangup(tcb->bypass->rq, nil);
    	localclose(c, nil);
    	break;
    }

`helperproc-test` ("a second server") failed 5 of 5 times with the kernel as it is, 0 of 5 with this.
It is in the sources here (2026); those of October 2025 do not have that line. Not looked at: whether
9front has it fixed since.

Not differences: 127.0.0.1 wants `ip/ipconfig loopback /dev/null 127.1` (the script does it); `rename-test`
fails as root; `ccdep-test` can fail when the clocks of machine and file server are a fraction of a second apart.
