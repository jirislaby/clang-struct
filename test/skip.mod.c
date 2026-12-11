// SQL: SELECT count(*) FROM sqlite_master WHERE type = 'table';
// EXPECT: ^0$

struct module { int x; };

struct module __this_module = { .x = 1 };
