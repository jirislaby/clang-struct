// SQL: SELECT group_concat(struct || '.' || member || '=' || load) FROM use_view WHERE src LIKE '%/anon-member.c';
// EXPECT: ^<anonymous>.a=0$

struct X {
	union {
		int a;
		long b;
	};
};

void fun(struct X *x)
{
	x->a = 1;
}
