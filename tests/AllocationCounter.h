#pragma once

// Allocation counter of the test binary (global operator new in AmpSlotTests.cpp).
// Set countAllocations around audio-thread code; allocations counts the calls of operator new.
extern thread_local bool countAllocations;
extern thread_local long allocations;
