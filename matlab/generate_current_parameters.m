%% init

U_bat   = 2;     % [V]   nominalni napeti baterie
C_bat   = 1.3;    % [Ah]  nominalni kapacita baterie
t_stab  = 500;   % [s]   doba stabilizace napeti baterie po odpojeni zateze
n       = 50;    % [-]   pocet mericich cyklu
R_load  = 0.5;   % [ohm] vybijejici odpor

%% calc

I_dis  = (U_bat/R_load)/20                        % [A] idealni vybijeci proud
t_on   = ((C_bat*3600))/(n*I_dis)     % [s] doba sepnuti zateze pri cyklickem vybijeni
t_off  = t_stab*1.2                          % [s] doba vypnuti zateze pri cyklickem vybijeni
t_cont = (C_bat*3600)/I_dis                  % [s] doba trvalni kontinualniho vybijeni

clear t_on t_off I_dis t_cont U_bat C_bat t_stab n R_load
