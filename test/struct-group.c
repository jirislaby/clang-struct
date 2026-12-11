// SQL: SELECT group_concat(x, ' ') FROM (SELECT s.type || ':' || s.name || '(' || ifnull(p.name, '-') || '):' || m.name || '@' || m.begLine || ':' || m.uses AS x FROM member m JOIN struct s ON m.struct = s.id LEFT JOIN struct p ON s.parent = p.id ORDER BY s.id, m.idx);
// EXPECT: ^s:H(-):<unnamed>@11:0 s:H(-):qlen@15:0 u:<anonymous>(H):<unnamed>@11:0 u:<anonymous>(H):list@11:1 s:<anonymous>(<anonymous>):next@12:1 s:<anonymous>(<anonymous>):prev@13:0 s:hl(<anonymous>):next@12:0 s:hl(<anonymous>):prev@13:1$

#define struct_group_tagged(TAG, NAME, MEMBERS...) \
	union { \
		struct { MEMBERS }; \
		struct TAG { MEMBERS } NAME; \
	}

struct H {
	struct_group_tagged(hl, list,
		struct H *next;
		struct H *prev;
	);
	int qlen;
};

void fun(struct H *h)
{
	h->next = h;
	h->list.prev = h;
}
