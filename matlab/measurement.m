%% Lead battery measurement

% We charge the battery

% First phase is to discharge battery completely using fixed U_OCVmin.
% In this phase, we aproximate SoC_cc using coulomb counting.
% The battery is being discharged in steps.
% The U_OCV needs to settle for us to measure and compare it.
% We get U_OCV - SoC_cc -> we aproximate polynomial model:
%
%        U_OCV (SoC_cc) = a0 + a1*SoC_cc + a2*SoC_cc^2 + a3*SoC_cc^3 +
%                         a4*exp( a5*(SoC-1) )

% We charge the battery

% Second phase aproximates SoC using the U_OCV(SoC_cc) model.
% This measurement requires us to discharge in steps to be able to measure
% true settled U_OCV.
% We compare this method to the coulomb counting from ph.1.

% We charge the battery

% In the third phase we can discharge the battery using continous load.
% In each of the load triggers in the previous phases, we measure internal
% resistance of the battery using:
%
%        R_int (SoC_cc) = (U_OCV - U_load_t0) / I_load
%
% In this phase we use this R_int for approximating true U_OCV even without
% waiting for it to settle.
% We use this U_OCV_est to estimate SoC using the U_OCV(SoC_cc) model.
%
%        U_OCV_est (t) = u(t) + i(t)*R_int(Soc_cc)


% Values:
%   Costar: capacity at 0 load = 180000As = 50Ah
%   V: nominal voltage = 12V

%% Init sim

load('measurement.mat')

SOC_init = 1.0;
Qe_init = (1-SOC_init)*Kc*Costar*interp1([theta_f Kt_Temps],[0 Kt],theta_init);

%% Generate measurement current signal

generate_current_timeseries

%% Start sim, get measurements

sim_data = sim('LeadAcidBattery', 'StopTime', string(Charge_Cycle_duration));
VBUS_t   = sim_data.simout_VBUS;
Ishunt_t = sim_data.simout_Ishunt;

%% Recognise phases and resample timeseries

meas_fr  = 10;   % Resampling frequency [Hz]
I_thresh = 0.01;  % Current deadband for phase detection [A]
%   Discharge: I < I_thresh  (current leaving battery, negative convention)
%   Charging:  I > I_thresh

% Build common uniform time grid
t_I = Ishunt_t.Time;   I_raw = Ishunt_t.Data;
t_V = VBUS_t.Time;     V_raw = VBUS_t.Data;

t_start   = max(t_I(1),   t_V(1));
t_end     = min(t_I(end), t_V(end));
t_uniform = (t_start : 1/meas_fr : t_end)';

% Linear interpolation onto the uniform grid
I_rs = interp1(t_I, I_raw, t_uniform, 'linear');
V_rs = interp1(t_V, V_raw, t_uniform, 'linear');

% Classify every sample: -1 = discharge, 0 = idle/transition, +1 = charge
phase_label = zeros(size(t_uniform));
phase_label(I_rs < I_thresh) = -1;
phase_label(I_rs > I_thresh) =  1;

% Find contiguous segments
d          = diff(phase_label);
seg_starts = [1; find(d ~= 0) + 1];            % index of first sample in segment
seg_ends   = [find(d ~= 0); numel(t_uniform)]; % index of last  sample in segment
seg_states = phase_label(seg_starts);          % label for each segment

% Drop idle/transient segments shorter than min_dur seconds
min_dur    = 5;   % [s]  – adjust if charge phases are very short
min_len    = meas_fr * min_dur;
keep       = (seg_states ~= 0) & ((seg_ends - seg_starts + 1) >= min_len);
seg_starts = seg_starts(keep);
seg_ends   = seg_ends(keep);
seg_states = seg_states(keep);

% Expected sequence after filtering:  -1, +1, -1, +1, -1
% (cyclic disch | CC-CV chg | cyclic disch | CC-CV chg | const disch)
disch_segs = find(seg_states == -1);
assert(numel(disch_segs) >= 3, ...
    'Phase detection failed: found %d discharge segments, expected 3.', ...
    numel(disch_segs));

% Index ranges for three measurement phases
ph1_rng = seg_starts(disch_segs(1)) : seg_ends(disch_segs(1));
ph2_rng = seg_starts(disch_segs(2)) : seg_ends(disch_segs(2));
ph3_rng = seg_starts(disch_segs(3)) : seg_ends(disch_segs(3));

% Six output arrays + time vectors
t_ph1      = t_uniform(ph1_rng);
Ishunt_ph1 = I_rs(ph1_rng);
VBUS_ph1   = V_rs(ph1_rng);

t_ph2      = t_uniform(ph2_rng);
Ishunt_ph2 = I_rs(ph2_rng);
VBUS_ph2   = V_rs(ph2_rng);

t_ph3      = t_uniform(ph3_rng);
Ishunt_ph3 = I_rs(ph3_rng);
VBUS_ph3   = V_rs(ph3_rng);

VBUS_ph1 = clip(VBUS_ph1, 1.9, 10);
VBUS_ph2 = clip(VBUS_ph2, 1.9, 10);
VBUS_ph3 = clip(VBUS_ph3, 1.9, 10);

% Report
fprintf('Phase 1 (cyclic disch):  %6.1f s   [%.1f – %.1f s]\n', ...
    t_ph1(end)-t_ph1(1), t_ph1(1),   t_ph1(end));
fprintf('Phase 2 (cyclic disch):  %6.1f s   [%.1f – %.1f s]\n', ...
    t_ph2(end)-t_ph2(1), t_ph2(1),   t_ph2(end));
fprintf('Phase 3 (const  disch):  %6.1f s   [%.1f – %.1f s]\n', ...
    t_ph3(end)-t_ph3(1), t_ph3(1),   t_ph3(end));

clear t_I t_V t_start t_end t_uniform I_raw V_raw I_rs V_rs ...
      phase_label d seg_starts seg_ends seg_states ...
      keep min_dur min_len disch_segs ...
      ph1_rng ph2_rng ph3_rng ...
      I_thresh meas_fr;

% Plot

figure('Name', 'Measurements')

% phase 1

subplot(2,3,1)
plot(t_ph1, Ishunt_ph1);
grid on
title('Phase 1: Shunt current measurement')
xlabel('time [s]')
ylabel('I_{shunt} [A]')

subplot(2,3,4)
plot(t_ph1, VBUS_ph1);
grid on
axis([min(t_ph1) max(t_ph1) 1.85 2.2])
title('Phase 1: Battery terminal voltage measurement')
xlabel('time [s]')
ylabel('VBUS [V]')

% phase 2

subplot(2,3,2)
plot(t_ph2, Ishunt_ph2);
grid on
title('Phase 2: Shunt current measurement')
xlabel('time [s]')
ylabel('I_{shunt} [A]')

subplot(2,3,5)
plot(t_ph2, VBUS_ph2);
grid on
axis([min(t_ph2) max(t_ph2) 1.85 2.2])
title('Phase 2: Battery terminal voltage measurement')
xlabel('time [s]')
ylabel('VBUS [V]')

% phase 3

subplot(2,3,3)
plot(t_ph3, Ishunt_ph3);
grid on
title('Phase 3: Shunt current measurement')
xlabel('time [s]')
ylabel('I_{shunt} [A]')

subplot(2,3,6)
plot(t_ph3, VBUS_ph3);
grid on
axis([min(t_ph3) max(t_ph3) 1.85 2.2])
title('Phase 3: Battery terminal voltage measurement')
xlabel('time [s]')
ylabel('VBUS [V]')

%% Get battery params (first phase)



%% CC + U_OCV poly (second phase)



%% CC + (U_OCV + R_int) poly (third phase)



%% plot

figure('Name','Coulomb counting vs SoC')
plot(SoC_model)
hold on
plot(soc_cc)
hold off
grid on
legend('SoC_{model}', 'SoC_{cc}')
