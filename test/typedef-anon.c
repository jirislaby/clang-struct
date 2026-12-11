// SQL: SELECT group_concat(type || ':' || name, ' ') FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^s:foo_t u:<unnamed>$

typedef struct {
	int a;
} foo_t;

union {
	int b;
} var;
