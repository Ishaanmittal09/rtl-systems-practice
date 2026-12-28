module uart_rx_fsm #(
    parameter CLK_FREQ  = 50000000,
    parameter BAUD_RATE = 9600
)(
    input  wire       clk,
    input  wire       rst,
    input  wire       rx,
    output reg  [7:0] rx_data,
    output reg        rx_done
);

    localparam integer TICKS_PER_BIT = CLK_FREQ / BAUD_RATE;
    localparam integer HALF_BIT      = TICKS_PER_BIT / 2;

    localparam [1:0] IDLE  = 2'd0;
    localparam [1:0] START = 2'd1;
    localparam [1:0] DATA  = 2'd2;
    localparam [1:0] STOP  = 2'd3;

    reg [1:0]  state;
    reg [15:0] baud_cnt;
    reg [2:0]  bit_idx;
    reg [7:0]  shift_reg;

    always @(posedge clk or posedge rst) begin
        if (rst) begin
            state     <= IDLE;
            baud_cnt  <= 16'd0;
            bit_idx   <= 3'd0;
            shift_reg <= 8'd0;
            rx_data   <= 8'd0;
            rx_done   <= 1'b0;
        end else begin
            rx_done <= 1'b0;
            case (state)
                IDLE: begin
                    if (rx == 1'b0) begin
                        baud_cnt <= 16'd0;
                        state    <= START;
                    end
                end

                START: begin
                    if (baud_cnt == HALF_BIT - 1) begin
                        baud_cnt <= 16'd0;
                        if (rx == 1'b0) begin
                            bit_idx <= 3'd0;
                            state   <= DATA;
                        end else begin
                            state <= IDLE;
                        end
                    end else begin
                        baud_cnt <= baud_cnt + 16'd1;
                    end
                end

                DATA: begin
                    if (baud_cnt == TICKS_PER_BIT - 1) begin
                        baud_cnt           <= 16'd0;
                        shift_reg[bit_idx] <= rx;
                        if (bit_idx == 3'd7)
                            state <= STOP;
                        else
                            bit_idx <= bit_idx + 3'd1;
                    end else begin
                        baud_cnt <= baud_cnt + 16'd1;
                    end
                end

                STOP: begin
                    if (baud_cnt == TICKS_PER_BIT - 1) begin
                        baud_cnt <= 16'd0;
                        state    <= IDLE;
                        if (rx == 1'b1) begin
                            rx_data <= shift_reg;
                            rx_done <= 1'b1;
                        end
                    end else begin
                        baud_cnt <= baud_cnt + 16'd1;
                    end
                end

                default: state <= IDLE;
            endcase
        end
    end

endmodule
