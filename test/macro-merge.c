// SQL: SELECT group_concat(member || '=' || quote(load), ' ') FROM (SELECT * FROM use_view WHERE src LIKE '%/macro-merge.c' ORDER BY id);
// EXPECT: ^a=0 c=0 b=1$

#define swap(a, b) do { typeof(a) __tmp = (a); (a) = (b); (b) = __tmp; } while (0)
#define read_once(x) (*(volatile typeof(x) *)&(x))
#define write_once(x, v) do { *(volatile typeof(x) *)&(x) = (v); } while (0)

struct A {
	int a, b, c;
};

int fun(struct A *x, int *y)
{
	swap(x->a, *y);
	write_once(x->c, 1);
	return read_once(x->b);
}
