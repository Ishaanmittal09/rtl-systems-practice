module ring_counter_4bit (
    input clk,
    input reset,
    output reg [3:0] dout
);

    always @(posedge clk or posedge reset) begin
        if (reset)
            dout <= 4'b0001;
        else
            dout <= {dout[2:0], dout[3]};
    end

endmodule
