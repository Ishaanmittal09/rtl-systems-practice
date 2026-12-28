module traffic_controller_4way (
    input clk,
    input reset,
    output reg [1:0] NS_light,  // 00=Red, 01=Green, 10=Yellow
    output reg [1:0] EW_light,  // 00=Red, 01=Green, 10=Yellow
    output reg [1:0] SN_light,
    output reg [1:0] WE_light
);

    localparam [2:0] NORTH_GREEN  = 3'd0;
    localparam [2:0] NORTH_YELLOW = 3'd1;
    localparam [2:0] EAST_GREEN   = 3'd2;
    localparam [2:0] EAST_YELLOW  = 3'd3;
    localparam [2:0] SOUTH_GREEN  = 3'd4;
    localparam [2:0] SOUTH_YELLOW = 3'd5;
    localparam [2:0] WEST_GREEN   = 3'd6;
    localparam [2:0] WEST_YELLOW  = 3'd7;

    localparam [3:0] GREEN_CYCLES  = 4'd10;
    localparam [3:0] YELLOW_CYCLES = 4'd2;

    reg [2:0] state;
    reg [3:0] timer;

    // Output logic (Moore - based on state)
    always @(*) begin
        NS_light = 2'b00;
        EW_light = 2'b00;
        SN_light = 2'b00;
        WE_light = 2'b00;
        case (state)
            NORTH_GREEN:  NS_light = 2'b01;
            NORTH_YELLOW: NS_light = 2'b10;
            EAST_GREEN:   EW_light = 2'b01;
            EAST_YELLOW:  EW_light = 2'b10;
            SOUTH_GREEN:  SN_light = 2'b01;
            SOUTH_YELLOW: SN_light = 2'b10;
            WEST_GREEN:   WE_light = 2'b01;
            WEST_YELLOW:  WE_light = 2'b10;
            default: ;
        endcase
    end

    // State transition on timer
    always @(posedge clk or posedge reset) begin
        if (reset) begin
            state <= NORTH_GREEN;
            timer <= 4'd0;
        end else begin
            timer <= timer + 4'd1;
            case (state)
                NORTH_GREEN:  if (timer == GREEN_CYCLES - 4'd1)  begin state <= NORTH_YELLOW; timer <= 4'd0; end
                NORTH_YELLOW: if (timer == YELLOW_CYCLES - 4'd1) begin state <= EAST_GREEN;   timer <= 4'd0; end
                EAST_GREEN:   if (timer == GREEN_CYCLES - 4'd1)  begin state <= EAST_YELLOW;  timer <= 4'd0; end
                EAST_YELLOW:  if (timer == YELLOW_CYCLES - 4'd1) begin state <= SOUTH_GREEN;  timer <= 4'd0; end
                SOUTH_GREEN:  if (timer == GREEN_CYCLES - 4'd1)  begin state <= SOUTH_YELLOW; timer <= 4'd0; end
                SOUTH_YELLOW: if (timer == YELLOW_CYCLES - 4'd1) begin state <= WEST_GREEN;   timer <= 4'd0; end
                WEST_GREEN:   if (timer == GREEN_CYCLES - 4'd1)  begin state <= WEST_YELLOW;  timer <= 4'd0; end
                WEST_YELLOW:  if (timer == YELLOW_CYCLES - 4'd1) begin state <= NORTH_GREEN;  timer <= 4'd0; end
                default: begin
                    state <= NORTH_GREEN;
                    timer <= 4'd0;
                end
            endcase
        end
    end

endmodule
