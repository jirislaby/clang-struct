// SQL: SELECT count(id) FROM use_view WHERE struct = 'A' AND member = 'list' AND src LIKE '%/offsetof.c';
// EXPECT: ^1$

struct A {
	int a;
	int list;
};

unsigned long fun(void)
{
	return __builtin_offsetof(struct A, list);
}
