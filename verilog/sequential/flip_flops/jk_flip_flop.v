module jk_flip_flop (
    input clk,       // Clock input
    input reset,     // Synchronous reset
    input j,         // J input
    input k,         // K input
    output reg q     // Output
);

always @(posedge clk) begin
    if (reset)
        q <= 1'b0;
    else begin
        case ({j, k})
            2'b00: q <= q;        // Hold
            2'b01: q <= 1'b0;     // Reset
            2'b10: q <= 1'b1;     // Set
            2'b11: q <= ~q;       // Toggle
        endcase
    end
end

endmodule
