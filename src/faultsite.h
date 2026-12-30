#pragma once
// The common failure path can run before the PE is loaded, or in the
// broker after it has dropped the interpreter's private working storage.
static u64 fault_pc;
static int arm;
