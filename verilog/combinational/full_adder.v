module full_adder(
    input  wire a,         // Input bit A
    input  wire b,         // Input bit B
    input  wire cin,       // Carry-in
    output wire sum,       // SUM output
    output wire carry      // CARRY output (carry-out)
);

    assign sum   = a ^ b ^ cin;               // XOR for sum
    assign carry = (a & b) | (b & cin) | (a & cin);  // Majority logic for carry

endmodule
