// SQL: SELECT group_concat(type || ':' || name, ' ') FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^s:foo_t u:var s:S s:ctrl s:ptr s:arr s:first s:<unnamed>$

typedef struct {
	int a;
} foo_t;

union {
	int b;
} var;

struct S {
	struct {
		int c;
	} ctrl;
	struct {
		int d;
	} *ptr;
	struct {
		int e;
	} arr[2][3];
	struct {
		int f;
	} first, second;
};

int x = sizeof(struct { int g; });
