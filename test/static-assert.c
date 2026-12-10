// SQL: SELECT group_concat(struct, ',') FROM struct_view WHERE src LIKE '%/static-assert.c';
// EXPECT: ^empty$

#define BUILD_BUG_ON_ZERO(e) ((int)sizeof(struct { _Static_assert(!(e), #e); }))

struct empty {};

int x = BUILD_BUG_ON_ZERO(0);
int y[] = { BUILD_BUG_ON_ZERO(sizeof(int) < 2), 1 };

int f(void)
{
	return BUILD_BUG_ON_ZERO(0);
}
