`timescale 1ns / 1ps

module adder_subtractor4 (
    input  [3:0] a,      // First operand
    input  [3:0] b,      // Second operand
    input        mode,   // 0 = Add, 1 = Subtract
    output [3:0] result, // 4-bit result
    output       cout    // Final carry-out
);

    // {cout, result} creates a 5-bit wire to catch the overflow.
    // If mode is 0: Add (a + b)
    // If mode is 1: Subtract using 2's complement (a + ~b + 1)
    
    assign {cout, result} = (mode == 1'b0) ? (a + b) : (a + ~b + 1'b1);

endmodule
