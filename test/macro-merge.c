// SQL: SELECT group_concat(member || '=' || quote(load), ' ') FROM (SELECT * FROM use_view WHERE src LIKE '%/macro-merge.c' ORDER BY id);
// EXPECT: ^a=0$

#define swap(a, b) do { typeof(a) __tmp = (a); (a) = (b); (b) = __tmp; } while (0)

struct A {
	int a;
};

void fun(struct A *x, int *y)
{
	swap(x->a, *y);
}
