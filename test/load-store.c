// SQL: SELECT group_concat(member || '=' || quote(load), ' ') FROM (SELECT * FROM use_view WHERE src LIKE '%/load-store.c' ORDER BY id);
// EXPECT: ^inc=0 addr=NULL cond=1 sz=NULL ptr=1 ret=1$

struct A {
	int ret, inc, addr, cond, sz;
	int *ptr;
};

void use(int *);

int fun(struct A *x)
{
	x->inc++;
	use(&x->addr);
	if (x->cond)
		return sizeof(x->sz);
	*x->ptr = 1;
	return x->ret;
}
