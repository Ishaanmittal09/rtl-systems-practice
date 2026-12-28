module johnson_counter_4bit (
    input clk,
    input reset,
    output reg [3:0] dout
);

    always @(posedge clk or posedge reset) begin
        if (reset)
            dout <= 4'b0000;
        else
            dout <= {dout[2:0], ~dout[3]};  // Feedback inverted MSB into LSB
    end

endmodule
