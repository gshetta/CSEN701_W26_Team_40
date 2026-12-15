% M3 angle-hold interruption test.
% Angles valid initially, invalid from 8-9 seconds, then valid again.

angleTest.time = [0; 8; 9; 25];
angleTest.signals.values = logical([1; 0; 1; 1]);
angleTest.signals.dimensions = 1;
set_param('MS_03_Team_40_Diagram', 'SimulationCommand', 'update')
