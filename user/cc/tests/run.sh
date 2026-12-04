#!/bin/sh
# On-Mac test of the C toolchain: compiles each test with cc, runs it and
# compares the output with the .expected file.
#   sh /usr/lib/gcc/tests/run.sh
# Prints "== name" before each test (so a crash shows which test and stage
# was running), then "ok name" or "FAIL name (stage, reason)". Plain sh only,
# it has to work with msh.

D=/usr/lib/gcc/tests
T=/var/tmp
failed=0

# name_O runs the test "name" with -O (listed one by one: msh has no ${n%_O});
# exp is the name of the test source and of its .expected file
for n in hello float int64 libc uconv libm fpio abi dconst dconst_O uconv_O abi_O multi string stdio stdlib fileio
do
    exp=$n
    cflags=""
    case $n in
    dconst_O) exp=dconst; cflags="-O" ;;
    uconv_O)  exp=uconv; cflags="-O" ;;
    abi_O)    exp=abi; cflags="-O" ;;
    esac
    case $exp in
    float) srcs="$D/float.c"; opts="-lm" ;;
    libc)  srcs="$D/libc.c"; opts="-lm" ;;
    uconv) srcs="$D/uconv.c"; opts="-lm" ;;
    libm)  srcs="$D/libm.c"; opts="-lm" ;;
    fpio)  srcs="$D/fpio.c"; opts="-lm" ;;
    multi) srcs="$D/multi_a.c $D/multi_b.c"; opts="" ;;
    *)     srcs="$D/$exp.c"; opts="" ;;
    esac
    echo "== $n"
    rm -f $T/t_$n $T/t_$n.out $T/ccx
    cc $srcs -o $T/t_$n $opts $cflags
    rc=$?
    if [ $rc -ne 0 ]
    then
        echo "FAIL $n (cc, exit $rc)"
        failed=1
    else
        $T/t_$n > $T/t_$n.out
        rc=$?
        if [ $rc -ne 0 ]
        then
            echo "FAIL $n (run, exit $rc)"
            failed=1
        elif cmp -s $T/t_$n.out $D/$exp.expected
        then
            echo "ok $n"
            rm -f $T/t_$n $T/t_$n.out
        else
            echo "FAIL $n (output differs, see $T/t_$n.out)"
            failed=1
        fi
    fi
    rm -f $T/ccx
done

# addrerr makes an odd-address word access. The kernel has to kill it with
# SIGBUS (non-zero exit) and keep running; it is the last test because a
# kernel bug here can panic the machine.
echo "== addrerr"
rm -f $T/t_addrerr
cc $D/addrerr.c -o $T/t_addrerr
rc=$?
if [ $rc -ne 0 ]
then
    echo "FAIL addrerr (cc, exit $rc)"
    failed=1
else
    $T/t_addrerr
    rc=$?
    if [ $rc -eq 0 ]
    then
        echo "FAIL addrerr (not killed, no address error)"
        failed=1
    else
        echo "ok addrerr (killed, exit $rc)"
        rm -f $T/t_addrerr
    fi
fi
rm -f $T/ccx

if [ $failed -eq 0 ]
then
    echo "ALL OK"
else
    echo "SOME TESTS FAILED"
fi
exit $failed
