module sr_flip_flop (
    input clk,       // Clock input
    input reset,     // Synchronous reset
    input s,         // Set input
    input r,         // Reset input
    output reg q     // Output
);

always @(posedge clk) begin
    if (reset)
        q <= 1'b0;
    else if (s && !r)
        q <= 1'b1;        // Set
    else if (!s && r)
        q <= 1'b0;        // Reset
    else
        q <= q;           // Hold (also keeps output defined for invalid s=r=1)
end

endmodule
