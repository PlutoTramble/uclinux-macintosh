
double fp_scan(neg, eneg, n, frac, expo, fraclen)
int neg, eneg, n, frac, expo, fraclen;
{
	double f, p, b;
	int e;
	//printf("neg=%d,eneg=%d,n=%d,frac=%d,expo=%d,fraclen=%d\n", neg,eneg,n,frac,expo,fraclen);
	f = frac;
	while (fraclen-->0)
		f /= 10;
	f += n;
	/* the exponent: 10 ** expo by squaring, then multiply or divide */
	if (expo > 0) {
		p = 1.0;
		b = 10.0;
		for (e = expo; e > 0; e >>= 1) {
			if (e & 1)
				p *= b;
			b *= b;
		}
		if (eneg)
			f /= p;
		else
			f *= p;
	}
	if (neg)
		f = -f;
	return f;
}
