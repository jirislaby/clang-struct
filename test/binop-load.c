// SQL: SELECT count(id) FROM use_view WHERE struct = 'A' AND member = 'b' AND load = 1 AND src LIKE '%/binop-load.c';
// EXPECT: ^2$

struct A {
	int a, b;
};

void fun(struct A *x, struct A *y)
{
	x->a = y->b;
	if (x->a == y->b) {}
}
