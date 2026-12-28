module counter_2bit_updown (
    input clk,           // Clock input
    input reset,         // Asynchronous active-high reset
    input mode,          // Mode select: 1 = Up count, 0 = Down count
    output reg [1:0] dout // 2-bit counter output
);

always @(posedge clk or posedge reset) begin
    if (reset)
        dout <= 2'b00;
    else if (mode)
        dout <= dout + 2'd1;
    else
        dout <= dout - 2'd1;
end

endmodule
