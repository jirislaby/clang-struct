// SQL: SELECT group_concat(s.name || ':' || ifnull(p.name, '-'), ' ') FROM struct s LEFT JOIN struct p ON s.parent = p.id ORDER BY s.id;
// EXPECT: ^A:- <anonymous>:A B:<anonymous> C:-$

struct A {
	union {
		int a;
		struct B {
			int b;
		} b;
	};
};

struct C {
	int c;
};
