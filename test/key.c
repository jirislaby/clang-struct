// SQL: SELECT group_concat(key, ' ') FROM (SELECT * FROM struct ORDER BY id);
// EXPECT: ^[^ ]*/key.c:6:1:s:A [^ ]*/key.c:6:1:s:A/0 [^ ]*/key.c:6:1:s:A/1 [^ ]*/key.c:11:1:s:x [^ ]*/key.c:11:1:s:x#1$

#define TWO void f(void) { struct { int a; } x; } void g(void) { struct { int b; } x; }

struct A {
	union { int a; };
	struct B { int b; } b;
};

TWO
