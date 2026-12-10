// SQL: SELECT count(id) FROM use_view WHERE struct = 'A' AND member = 'b' AND implicit = 0 AND src LIKE '%/array-ILE.c';
// EXPECT: ^2$

struct A {
	int a, b;
};

/* elided braces */
struct A arr[] = { 1, 2, 3, 4 };
