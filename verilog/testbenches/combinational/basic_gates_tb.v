`timescale 1ns / 1ps

module basic_gates_tb;

    // Inputs (Registers for driving stimulus)
    reg tb_a;
    reg tb_b;

    // Outputs (Wires for observing results)
    wire y_and, y_or, y_not, y_nand, y_nor, y_xor, y_xnor;

    // Instantiate the Design Under Test (DUT) for each gate
    and_gate  u_and  (.a(tb_a), .b(tb_b), .y(y_and));
    or_gate   u_or   (.a(tb_a), .b(tb_b), .y(y_or));
    not_gate  u_not  (.a(tb_a),           .y(y_not)); // Note: NOT only takes 'a'
    nand_gate u_nand (.a(tb_a), .b(tb_b), .y(y_nand));
    nor_gate  u_nor  (.a(tb_a), .b(tb_b), .y(y_nor));
    xor_gate  u_xor  (.a(tb_a), .b(tb_b), .y(y_xor));
    xnor_gate u_xnor (.a(tb_a), .b(tb_b), .y(y_xnor));

    // Integer for loop iteration
    integer i;

    // Test sequence
    initial begin
        // Setup waveform dumping for GTKWave or Vivado
        $dumpfile("basic_gates.vcd");
        $dumpvars(0, basic_gates_tb);
        
        $display("=====================================================================");
        $display(" A | B || AND | OR | NOT(A) | NAND | NOR | XOR | XNOR");
        $display("=====================================================================");

        // Loop through all 4 possible combinations of A and B (00, 01, 10, 11)
        for (i = 0; i < 4; i = i + 1) begin
            {tb_a, tb_b} = i;  // Assign the 2-bit loop counter to A and B
            #10;               // Wait 10 time units for signals to propagate
            
            // Print the results for the current combination
            $display(" %b | %b ||  %b  | %b  |   %b    |  %b   |  %b  |  %b  |  %b", 
                      tb_a, tb_b, y_and, y_or, y_not, y_nand, y_nor, y_xor, y_xnor);
        end

        $display("=====================================================================");
        $finish; // End simulation
    end

endmodule
