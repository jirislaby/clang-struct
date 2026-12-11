list(APPEND test_files
	anon-member.c
	array-ILE.c
	binop-load.c
	call-load.c
	complex-ILE.c
	key.c
	load-store.c
	macro-bitfield.c
	macro-merge.c
	nested_struct.c
	offsetof.c
	packed.c
	parent.c
	pre-order.c
	same-line.c
	skip.mod.c
	static-assert.c
	struct-group.c
	unnamed-name.c
	union-ILE.c
)

set(LLVM_OPTIONAL_SOURCES ${test_files}
	macro-cond.h
	macro-cond1.c
	macro-cond2.c
	macro-expand.c
	trial.h
	trial.c
)

foreach(test_file IN LISTS test_files)
	add_test(NAME ${test_file}
		COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_test.sh ${CMAKE_CURRENT_SOURCE_DIR}/${test_file})
endforeach()
