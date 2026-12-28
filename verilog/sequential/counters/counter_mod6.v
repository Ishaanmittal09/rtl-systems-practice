module counter_mod6 (
    input clk,           // Clock input
    input reset,         // Asynchronous reset
    output reg [2:0] dout // 3-bit counter output
);

// Count 0 to 5 and wrap to 0
always @(posedge clk or posedge reset) begin
    if (reset)
        dout <= 3'd0;
    else if (dout >= 3'd5)
        dout <= 3'd0;
    else
        dout <= dout + 3'd1;
end

endmodule
