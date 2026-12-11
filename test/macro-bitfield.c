// SQL: SELECT group_concat(name || '#' || idx, ' ') FROM (SELECT * FROM member ORDER BY idx);
// EXPECT: ^a#0 <unnamed>#1 <unnamed>#2 b#3$

#define PAD int :3; int :5;

struct A {
	int a;
	PAD
	int b;
};
