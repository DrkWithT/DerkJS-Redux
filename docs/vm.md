### DerkJS VM

#### Basics
 - Stack-based value passing
    - Temporary stack
    - Environments stack / chain
    - Completion record stack
 - TCO dispatch with hot data passed directly to opcode handlers
 - In-place value ops / super-instructions?
 - Mark & sweep GC

#### Call Layout on Stack:
```
EXAMPLE: call of foo(1, 2):
-----------------
TEMP STACK, pre-call:
| Value(2)  | <-- STACK[SP]
| Value(1)  |
| ref?this  | <-- STACK[CALLEE_BP + 1] is thisArg?
| ref(foo)  | <-- STACK[CALLEE_BP] uses CALLEE_BP = SP - (ARGC + 1)
-----------------
Begin call:
1. Push blank environment.
2. Load normal args to Environment with LOAD_NAMES <N> super-instruction.
3. Bind `this` to self's environment IFF the call is regular. Constructor calls make a new `this` object. 
-------...-------
End call:
1. Pop environment IFF there's no function returned, leaving a completion record with the return value. Otherwise, a closure is returned in the record.
2. The destination of the callee's result gets the unpacked [[value]].
```

#### Normal Opcodes
 - NOP
 - PUSH_UNDEF
 - PUSH_NULL
 - PUSH_BOOL
 - PUSH_NAN
 - PUSH_CONST
 - ENTER_ENV
 - LEAVE_ENV
 - MAKE_OBJ
 - GET_OWN_PROP
 - SET_OWN_PROP
 - DEL_OWN_PROP
 - GET_PROP
 - SET_PROP
 - NEGATE_BOOL
 - NEGATE_NUM
 - MOD
 - MUL
 - DIV
 - ADD
 - SUB
 - JUMP_EQ
 - JUMP_NE
 - JUMP_LT
 - JUMP_LTE
 - JUMP_GT
 - JUMP_GTE
 - JUMP_IF
 - JUMP_ELSE
 - JUMP
 - CALL
 - CALL_CTOR
 - RET
 - RET_CLOSURE ?

#### Super Opcodes ?
 - MOD_K
 - MUL_K
 - DIV_K
 - ADD_K
 - SUB_K
