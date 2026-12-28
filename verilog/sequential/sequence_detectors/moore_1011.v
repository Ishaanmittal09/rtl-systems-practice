module moore_1011 (
    input  wire clk,      // Clock input
    input  wire reset,    // Async active-high reset
    input  wire in,       // Serial input bit
    output reg  out       // High when sequence "1011" is detected
);

    localparam [2:0] IDLE     = 3'd0;
    localparam [2:0] GOT_1    = 3'd1;
    localparam [2:0] GOT_10   = 3'd2;
    localparam [2:0] GOT_101  = 3'd3;
    localparam [2:0] GOT_1011 = 3'd4;

    reg [2:0] current_state, next_state;

    // Sequential state transition
    always @(posedge clk or posedge reset) begin
        if (reset)
            current_state <= IDLE;
        else
            current_state <= next_state;
    end

    // Combinational next-state logic (overlapping)
    always @(*) begin
        case (current_state)
            IDLE:     next_state = in ? GOT_1    : IDLE;
            GOT_1:    next_state = in ? GOT_1    : GOT_10;
            GOT_10:   next_state = in ? GOT_101  : IDLE;
            GOT_101:  next_state = in ? GOT_1011 : GOT_10;
            GOT_1011: next_state = in ? GOT_1    : GOT_10;
            default:  next_state = IDLE;
        endcase
    end

    // Moore output depends only on current state
    always @(*) begin
        out = (current_state == GOT_1011);
    end

endmodule
