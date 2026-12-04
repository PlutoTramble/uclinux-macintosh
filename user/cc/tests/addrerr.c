/* Regression test for the 68000 address error path in the kernel.
 *
 * A word access to an odd address makes the 68000 take an address error
 * (vector 3).  The kernel must kill this process with SIGBUS and carry on;
 * it used to panic with "Bad trap from supervisor state".
 *
 * run.sh expects a NON-zero exit status here.  If the program survives
 * (exit 0), the CPU or emulator did not trap the odd access.
 */

static long buf[2];

int main(void)
{
    volatile short *p = (volatile short *) ((char *) buf + 1);
    short v;

    v = *p;		/* address error on a 68000 */
    return v == 12345 ? 2 : 0;
}
