// https://github.com/llvm/llvm-project/issues/83559
// The struct has to be stored before its use.
// SQL: SELECT count(id) FROM use_view WHERE member = 'x' AND load = 0 AND src LIKE '%/pre-order.c';
// EXPECT: ^1$

void put(unsigned short val, void *p)
{
	struct {
		unsigned short x;
	} *pp = p;
	pp->x = val;
}
