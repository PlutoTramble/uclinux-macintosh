
#include <stdio.h>

#define PSH(X) (*(buf++)=(X))
#define PSH1(X) (*(buf--)=(X))
#define PEEK() buf[-1]
#define POP() *(--buf) = '\0'

#define PLUS 1
#define SPACE 2

char * gcvt(double f, size_t ndigit, char * buf)
{
  int i, nint;
  unsigned long long z,k,p10;
  char *c = buf;
  double scal;
  int   sign = 0;

  if((int)ndigit == -1)
    ndigit = 5;

  /* The number is scaled to an integer with ndigit decimals and rounded
   * once, so a carry (99.999 -> 100.00) is part of the integer and the
   * number of digits is known before anything is written.  An unsigned
   * long long holds 10**19 at most.
   */
  if (ndigit > 19)
	  ndigit = 19;

  if (f < 0.0) {
    sign = 1;
    f = -f;
  }

  scal = 1;
  for (i=ndigit; i>0; i--)
	  scal *= 10;
  /* a value too big to scale loses decimals instead of overflowing */
  while (ndigit > 0 && f * scal >= 1.0e19) {
	  ndigit--;
	  scal /= 10;
  }

  p10 = 1;
  for (i=ndigit; i>0; i--)
	  p10 *= 10;
  z = f * scal + 0.5;
  k = z / p10;			/* integer part */
  z = z % p10;			/* decimals */

  nint = 1;
  for (p10 = k; p10 >= 10; p10 /= 10)
	  nint++;

  buf += sign + nint + (ndigit > 0 ? ndigit + 1 : 0);

  PSH1(0);

  if(ndigit > 0) {
    for (i = 0;i < ndigit;i++)
    {
      PSH1('0'+ (z % 10));
	   z /= 10;
    }
    PSH1('.');
  }

  do {
    PSH1('0'+ (k % 10));
    k /= 10;
  }while (k);

  if (sign)
    PSH1('-');
  return c;
}


