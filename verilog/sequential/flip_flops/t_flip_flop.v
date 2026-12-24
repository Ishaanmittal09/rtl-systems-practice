module t_flip_flop (
    input clk,
    input reset,
    input t,
    output reg q
);

    initial q = 0;

    always @(posedge clk) begin
        if (reset)
            q <= 0;
        else if (t)
            q <= ~q;
        else
            q <= q;
    end

endmodule
