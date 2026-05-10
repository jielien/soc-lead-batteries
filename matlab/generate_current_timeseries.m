%% Lead Battery Measurement - Load Current Profile
%
% Generates a piecewise-constant current timeseries [A] for a three-phase
% battery characterisation procedure:
%
%   Phase 1  -  Stepped discharge  (OCV settling after each pulse)
%               -> yields U_OCV vs SoC_cc data for polynomial model fit
%
%   Phase 2  -  Stepped discharge  (model-based SoC estimation)
%               -> compares U_OCV(SoC_cc) model against coulomb counting
%
%   Phase 3  -  Continuous discharge
%               -> R_int is used to estimate U_OCV_est on-the-fly
%               -> SoC is tracked via U_OCV(SoC_cc) model
%
% Between every phase the battery is fully recharged (negative current).
% Charging profile: CC at I_chg, then linearly tapers to 0 over t_charge_end.
%
% Convention:
%   I > 0  ... discharge (load current flowing out of battery)
%   I < 0  ... charge
%   I = 0  ... rest / OCV settling
%
% The variable  Charge_Cycle  is a MATLAB timeseries object with ZOH interpolation.
% The linear taper is approximated with n_taper_steps discrete steps.

%% Parameters

I_dis   = -0.2;      % Discharge current magnitude             [A]
I_chg   =  4.1;      % Charge current (CC phase)               [A]
I_rest  =  0;      % Rest / settling current                 [A]

% Phase 1 & 2 - stepped discharge
n_steps     = 50;   % Number of discharge pulses per phase    [-]
t_pulse     = 468;  % Duration of each discharge pulse        [s]
t_settle    = 600;   % OCV settling time after each pulse      [s]

% Charging between phases (CC + linear taper)
t_charge      = 54200;   % Total charge duration (CC + taper)  [s]
t_charge_end  = 25000;   % Duration of linear taper portion     [s]
t_rest_post   = 2600;     % Post-charge rest before next phase   [s]
n_taper_steps = 4000;      % Steps used to approximate linear taper (more = smoother)

% Phase 3 - continuous discharge
t_continuous = 23400;  % Continuous discharge duration         [s]
t_end_rest   = 7800;   % Final rest after phase 3              [s]

%% Helper: rectangular discharge pulse
% Appends a constant-current pulse followed by a rest period.

    function pts = add_pulse(pts, t_start, duration, i_val, t_after, i_after)
        pts(end+1,:) = [t_start,                      i_val  ];
        pts(end+1,:) = [t_start + duration,            i_val  ];
        pts(end+1,:) = [t_start + duration,            i_after];
        pts(end+1,:) = [t_start + duration + t_after,  i_after];
    end

%% Helper: CC + linear taper charge
% Phase 1: constant current I_chg for t_cc seconds.
% Phase 2: current decreases linearly from I_chg to 0 over t_taper seconds,
%          approximated with n_steps_taper equal-width ZOH steps.
% Phase 3: rest for t_rest seconds.

    function [pts, t] = add_charge(pts, t_start, ...
                                   i_chg, t_cc, t_taper, n_steps_taper, ...
                                   t_rest, i_rest)
        % CC phase
        pts(end+1,:) = [t_start,        i_chg];
        pts(end+1,:) = [t_start + t_cc, i_chg];

        % Linear taper: n_steps_taper staircase steps from i_chg down to 0
        dt     = t_taper / n_steps_taper;
        t_step = t_start + t_cc;

        for s = 1:n_steps_taper
            % Mid-point current of this step (downward staircase)
            i_step = i_chg * (1 - s/n_steps_taper);
            pts(end+1,:) = [t_step,      i_step];
            pts(end+1,:) = [t_step + dt, i_step];
            t_step = t_step + dt;
        end
        % t_step == t_start + t_cc + t_taper here

        % Post-charge rest
        pts(end+1,:) = [t_step,           i_rest];
        pts(end+1,:) = [t_step + t_rest,  i_rest];

        t = t_step + t_rest;
    end

%% Build corner-point table

pts = [2000, I_rest];
t   = 2000;

t_cc = t_charge - t_charge_end;   % CC duration for each charge event

% Phase 1 : Stepped discharge
fprintf('Phase 1 start : t = %6.0f s\n', t);

for k = 1:n_steps
    pts = add_pulse(pts, t, t_pulse, I_dis, t_settle, I_rest);
    t   = t + t_pulse + t_settle;
end

fprintf('Phase 1 end   : t = %6.0f s\n', t);

% Charge 1 (CC + taper)
[pts, t] = add_charge(pts, t, I_chg, t_cc, t_charge_end, n_taper_steps, ...
                      t_rest_post, I_rest);

fprintf('Charge 1 done : t = %6.0f s\n', t);

% Phase 2 : Stepped discharge (model validation)
fprintf('Phase 2 start : t = %6.0f s\n', t);

for k = 1:n_steps
    pts = add_pulse(pts, t, t_pulse, I_dis, t_settle, I_rest);
    t   = t + t_pulse + t_settle;
end

fprintf('Phase 2 end   : t = %6.0f s\n', t);

% Charge 2 (CC + taper)
[pts, t] = add_charge(pts, t, I_chg, t_cc, t_charge_end, n_taper_steps, ...
                      t_rest_post, I_rest);

fprintf('Charge 2 done : t = %6.0f s\n', t);

% Phase 3 : Continuous discharge
fprintf('Phase 3 start : t = %6.0f s\n', t);

pts = add_pulse(pts, t, t_continuous, I_dis, t_end_rest, I_rest);
t   = t + t_continuous + t_end_rest;

fprintf('Phase 3 end   : t = %6.0f s  (total = %.1f h)\n', t, t/3600);

%% Raw output
I_raw = pts;   % [N x 2]  col 1 = time [s],  col 2 = current [A]

%% Timeseries object
Charge_Cycle                        = timeseries(I_raw(:,2), I_raw(:,1), ...
                                                 'Name', 'Load_Current');
Charge_Cycle.TimeInfo.Units         = 'seconds';
Charge_Cycle.DataInfo.Units         = 'A';
Charge_Cycle.DataInfo.Interpolation = tsdata.interpolation('zoh');
Charge_Cycle_duration = t;

%% Clean up
clear I_chg I_dis I_raw I_rest k n_steps n_taper_steps pts t ...
      t_cc t_charge t_charge_end t_continuous t_end_rest ...
      t_pulse t_rest_post t_settle