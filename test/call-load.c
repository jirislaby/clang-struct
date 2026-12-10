// SQL: SELECT count(id) FROM use_view WHERE struct = 'A' AND load = 1 AND src LIKE '%/call-load.c';
// EXPECT: ^4$

int printf(const char *, ...);

struct A {
	int a, b, c;
	void (*fn)(int);
};

void fun(struct A *x)
{
	printf("%d %d", x->a, x->b);
	x->fn(x->c);
}
