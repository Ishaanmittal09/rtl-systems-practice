module counter_2bit (
    input clk,           // Clock input
    input reset,         // Asynchronous active-high reset
    output reg [1:0] dout // 2-bit counter output
);

always @(posedge clk or posedge reset) begin
    if (reset)
        dout <= 2'd0;
    else
        dout <= dout + 2'd1;
end

endmodule
