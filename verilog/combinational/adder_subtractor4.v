`timescale 1ns / 1ps

module adder_subtractor4 (
    input  [3:0] a,      // First operand
    input  [3:0] b,      // Second operand
    input        mode,   // 0 = Add, 1 = Subtract
    output [3:0] result, // 4-bit result
    output       cout    // Final carry-out
);

    wire [3:0] b_eff = mode ? ~b : b;

    // 5-bit addition so ~b stays 4-bit before zero-extension
    assign {cout, result} = {1'b0, a} + {1'b0, b_eff} + mode;

endmodule
