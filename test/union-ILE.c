// SQL: SELECT group_concat(member) FROM use_view WHERE struct = 'U' AND src LIKE '%/union-ILE.c';
// EXPECT: ^b$

union U {
	int a;
	long b;
};

union U u = { .b = 1 };
