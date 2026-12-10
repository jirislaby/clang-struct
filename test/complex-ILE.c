// SQL: SELECT count(id) FROM use_view WHERE struct = 'A' AND member = 'a' AND src LIKE '%/complex-ILE.c';
// EXPECT: ^1$

struct A {
	int a;
} a = { 1 };

_Complex double z = { 1.0, 2.0 };
