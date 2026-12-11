// SQL: SELECT group_concat(type || ':' || name || ':' || nameKind, ' ') FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^s:foo_t:typedef u:var:decl s:S:tag s:ctrl:decl s:ptr:decl s:arr:decl s:first:decl s:<anonymous>:none s:<unnamed>:none s:<unnamed>:none$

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
	struct {
		int g;
	};
};

typedef struct {
	int z;
} *zp_t;
zp_t q;

int x = sizeof(struct { int h; });
