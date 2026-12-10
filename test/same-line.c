// SQL: SELECT uses FROM member_view WHERE struct = 'A' AND member = 'a' AND src LIKE '%/same-line.c';
// EXPECT: ^2$

struct A {
	int a;
};

void fun(struct A *x)
{
	x->a = x->a + 1;
}
