#pragma once
struct Servo { int last = -1; void attach(int) {} void write(int a) { last = a; } };
