// SQL: SELECT group_concat(key, ' ') FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^[^ ]*/key.c:6:1:s:A [^ ]*/key.c:6:1:s:A/0 [^ ]*/key.c:6:1:s:A/1 [^ ]*/key.c:11:1:s:<unnamed> [^ ]*/key.c:11:1:s:<unnamed>#1$

#define TWO int two = sizeof(struct { int x; }) + sizeof(struct { int y; });

struct A {
	union { int a; };
	struct B { int b; } b;
};

TWO
