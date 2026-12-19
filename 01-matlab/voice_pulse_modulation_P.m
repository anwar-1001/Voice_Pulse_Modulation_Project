%% Voice Communication System Using Analog and Digital Pulse Modulation
% Stages 1 to 7 for the 5 required techniques:
%   Analog Pulse Modulation : PAM, PWM, PPM
%   Digital Pulse Modulation: PCM, DM

clear;
clc;
close all;
rng(1); 

%% ==================== SYSTEM PARAMETERS ====================
Fs        = 8000;                   
L         = 64;                    
fsim      = Fs * L;                 
snr_dB    = 9;                      
sweep_dB  = [0 3 6 9 12 15 20 30];  
playAudio = false;                  

% Digital parameters (equal 64 kbps bit rate for PCM and DM)
NB        = 8;                      
R         = 8;                      
delta     = 0.03;                   
dm_leak   = 0.99;                   

% Analog pulse modulation parameters
W0 = 0.1; W1 = 0.9;                 
PW = 4;                             
P0 = 2; P1 = L - PW - 2;            

wavFile   = 'my_voice.wav';         

%% ==================== STAGE 1 | VOICE SIGNAL ACQUISITION ====================
[x, fs0] = audioread(wavFile);
if size(x, 2) > 1
    x = mean(x, 2);                 % Convert stereo to mono and overwrite as mono WAV
    audiowrite(wavFile, x, fs0);
end
x   = x(:);
dur = numel(x) / fs0;
fprintf('STAGE 1 | Audio loaded: fs = %d Hz, duration = %.2f s, samples = %d\n', fs0, dur, numel(x));

figure('Name', 'Stage 1 - Original Voice');
plot((0:numel(x)-1) / fs0, x);
xlabel('Time (s)'); ylabel('Amplitude');
title(sprintf('Stage 1: Original Voice Recording (fs = %d Hz, Duration = %.2f s)', fs0, dur));
grid on;

if playAudio
    sound(x, fs0);
    pause(dur + 0.5);
end

%% ==================== STAGE 2 | SIGNAL PREPARATION ====================
% Anti-aliasing low-pass filter at 3.4 kHz (zero-phase) before resampling to Fs
h_aa  = fir1(254, 3400 / (fs0 / 2));
xf    = filtfilt(h_aa, 1, x);
m     = resample(xf, Fs, fs0);
m     = m(:);
scale = max(abs(m));                
m     = m / scale;                  
N     = numel(m);
t     = (0:N-1)' / Fs;

fprintf('STAGE 2 | Prepared signal: Fs = %d Hz, N = %d samples, scale = %.4f, fsim = %d Hz\n', ...
    Fs, N, scale, fsim);

% Dynamic zoom window (works for any recording duration)
n0 = min(round(0.3 * N), max(1, N - 100));
z  = n0 + (1:80);

figure('Name', 'Stage 2 - Prepared Message and Samples');
plot(t(z), m(z), '-'); hold on;
stem(t(z), m(z), 'filled'); hold off;
xlabel('Time (s)'); ylabel('Normalized Amplitude');
title('Stage 2: Prepared Voice Message and Discrete Samples (Zoom)');
legend('Message Envelope', 'Discrete Samples'); grid on;

%% ==================== STAGES 3, 4 & 5 | TX, CHANNEL & RX ====================
% Stage 4: Power-normalized AWGN channel (equal transmit power across all 5 systems)
awgn_chan = @(s, snr) s + sqrt(mean(s.^2) / 10^(snr / 10)) * randn(size(s));
chan      = @(s) awgn_chan(s, snr_dB); 
chan0     = @(s) s;                     

names = {'PAM', 'PWM', 'PPM', 'PCM', 'DM'};
TX    = cell(1, 5);
RX    = cell(1, 5);
REC   = cell(1, 5);
RECq  = cell(1, 5);
BER   = nan(1, 5);

% Upsample prepared signal by R for DM (64 kHz)
mi = resample(m, R, 1);

for pass = 1:2
    if pass == 1, ch = chan; else, ch = chan0; end

    % 1) PAM (Flat-Top Sampling)
    tx = pam_tx(m, L); rx = ch(tx); y = pam_rx(rx, L);
    if pass == 1, TX{1}=tx; RX{1}=rx; REC{1}=y; else, RECq{1}=y; end

    % 2) PWM (Pulse Width Modulation)
    tx = pwm_tx(m, L, W0, W1); rx = ch(tx); y = pwm_rx(rx, L, W0, W1);
    if pass == 1, TX{2}=tx; RX{2}=rx; REC{2}=y; else, RECq{2}=y; end

    % 3) PPM (Pulse Position Modulation)
    tx = ppm_tx(m, L, PW, P0, P1); rx = ch(tx); y = ppm_rx(rx, L, PW, P0, P1);
    if pass == 1, TX{3}=tx; RX{3}=rx; REC{3}=y; else, RECq{3}=y; end

    % 4) PCM (Uniform 8-bit Quantization + Bipolar NRZ + Regenerative Detector)
    [bits, tx] = pcm_tx(m, NB, L); rx = ch(tx);
    rbits = pcm_detect(rx, L / NB);
    y = pcm_decode(rbits, NB);
    if pass == 1, TX{4}=tx; RX{4}=rx; REC{4}=y; BER(4)=mean(rbits ~= bits); else, RECq{4}=y; end

    % 5) DM (Delta Modulation + Leaky Integrator + LPF)
    [bits, tx] = dm_tx(mi, delta, L / R); rx = ch(tx);
    rbits = pcm_detect(rx, L / R);
    y = dm_rx(rbits, delta, R, Fs, dm_leak); y = y(1:N);
    if pass == 1, TX{5}=tx; RX{5}=rx; REC{5}=y; BER(5)=mean(rbits ~= bits); else, RECq{5}=y; end
end

%% ==================== STAGE 6 | VOICE RECONSTRUCTION ====================
audiowrite('original_8k.wav', m * scale, Fs);
for k = 1:5
    out = REC{k}(:) * scale;            
    out = out / max(1, max(abs(out)));  
    fname = sprintf('rec_%s.wav', names{k});
    audiowrite(fname, out, Fs);
    if playAudio
        fprintf('Playing reconstructed %s (%s)...\n', names{k}, fname);
        sound(out, Fs);
        pause(N / Fs + 0.5);
    end
end
fprintf('STAGE 6 | Saved original_8k.wav and 5 reconstructed WAV files at Fs = %d Hz.\n', Fs);

%% ==================== STAGE 7 | VISUALIZATION & PERFORMANCE ANALYSIS ====================
mse_fn  = @(a, b) mean((a(:) - b(:)).^2);
sqnr_fn = @(a, b) 10 * log10(sum(a(:).^2) / max(eps, sum((a(:) - b(:)).^2)));

fprintf('\n=== STAGE 7 | Performance Metrics at Channel SNR = %g dB ===\n', snr_dB);
fprintf('SQNR definition: 10*log10( sum(m.^2) / sum((m - m_q).^2) ) [noiseless quantization error]\n');
fprintf('Bit Rate: PCM = Fs * NB = %.1f kbps | DM = Fs * R = %.1f kbps\n\n', Fs*NB/1e3, Fs*R/1e3);

fprintf('%-6s %12s %14s %15s %12s %10s\n', ...
    'Tech', 'MSE (noisy)', 'SNRout (dB)', 'SQNR no-noise', 'BER', 'Rate kbps');
for k = 1:5
    r = REC{k}(:); rq = RECq{k}(:);
    rate = NaN;
    if k == 4, rate = Fs * NB / 1e3; elseif k == 5, rate = Fs * R / 1e3; end
    fprintf('%-6s %12.3e %14.2f %15.2f %12.2e %10.1f\n', ...
        names{k}, mse_fn(m, r), sqnr_fn(m, r), sqnr_fn(m, rq), BER(k), rate);
end
fprintf('PCM theoretical SQNR (full-scale sine) = %.2f dB (6.02*NB + 1.76)\n', 6.02*NB + 1.76);

% Figure 1 (Stage 4 & 7): Transmitted vs Received Waveforms
seg = n0 * L + (1:6*L);
figure('Name', 'Stage 4 & 7 - Transmitted and Received Waveforms');
for k = 1:5
    subplot(5, 2, 2*k - 1);
    plot(seg / fsim * 1e3, TX{k}(seg)); title([names{k} ' Transmitted']); grid on;
    subplot(5, 2, 2*k);
    plot(seg / fsim * 1e3, RX{k}(seg)); title([names{k} ' Received (AWGN)']); grid on;
end
xlabel('Time (ms)');

% Figure 2 (Stage 7): Original vs Reconstructed Voice Waveforms
figure('Name', 'Stage 7 - Original vs Reconstructed Comparison');
for k = 1:5
    subplot(5, 1, k);
    plot(t, m); hold on; plot(t, REC{k}); hold off;
    title(sprintf('%s: MSE = %.2e | SNRout = %.2f dB', names{k}, mse_fn(m, REC{k}), sqnr_fn(m, REC{k})));
    legend('Original', 'Reconstructed'); grid on;
end
xlabel('Time (s)');

% Figure 3 (Stage 7): Channel Noise Sweep (Effect of Channel Noise & Bit Errors)
MSEs = zeros(numel(sweep_dB), 5);
SNRs = zeros(numel(sweep_dB), 5);
BERs = zeros(numel(sweep_dB), 2);   % PCM, DM

for i = 1:numel(sweep_dB)
    c = @(v) awgn_chan(v, sweep_dB(i));
    y = zeros(N, 5);

    y(:, 1) = pam_rx(c(pam_tx(m, L)), L);
    y(:, 2) = pwm_rx(c(pwm_tx(m, L, W0, W1)), L, W0, W1);
    y(:, 3) = ppm_rx(c(ppm_tx(m, L, PW, P0, P1)), L, PW, P0, P1);

    [b, tx] = pcm_tx(m, NB, L); rb = pcm_detect(c(tx), L / NB);
    y(:, 4) = pcm_decode(rb, NB); BERs(i, 1) = mean(rb ~= b);

    [b, tx] = dm_tx(mi, delta, L / R); rb = pcm_detect(c(tx), L / R);
    yy = dm_rx(rb, delta, R, Fs, dm_leak); y(:, 5) = yy(1:N); BERs(i, 2) = mean(rb ~= b);

    for k = 1:5
        MSEs(i, k) = mse_fn(m, y(:, k));
        SNRs(i, k) = sqnr_fn(m, y(:, k));
    end
end

figure('Name', 'Stage 7 - Channel Noise Sweep');
subplot(1, 2, 1);
semilogy(sweep_dB, MSEs, 'o-', 'LineWidth', 1.2); grid on;
xlabel('Channel SNR (dB)'); ylabel('MSE'); title('MSE vs Channel SNR');
legend(names, 'Location', 'southwest');

subplot(1, 2, 2);
plot(sweep_dB, SNRs, 'o-', 'LineWidth', 1.2); grid on;
xlabel('Channel SNR (dB)'); ylabel('Output SNR (dB)'); title('Output SNR vs Channel SNR');
legend(names, 'Location', 'northwest');

disp(table(sweep_dB(:), BERs(:,1), BERs(:,2), 'VariableNames', {'SNR_dB', 'BER_PCM', 'BER_DM'}));

%% ==================== LOCAL FUNCTIONS ====================

%  PAM (Flat-Top Sampling, 50% Duty Cycle) ---
function w = pam_tx(m, L)
    a = (m(:) + 1) / 2;
    f = zeros(numel(m), L);
    f(:, 1:L/2) = repmat(a, 1, L/2);
    w = reshape(f.', [], 1);
end

function y = pam_rx(r, L)
    f = reshape(r, L, []).';
    y = 2 * mean(f(:, 1:L/2), 2) - 1;
    y = min(max(y, -1), 1);
end

%  PWM (Mean-Based Pulse Width Measurement) ---
function w = pwm_tx(m, L, W0, W1)
    wd = round((W0 + (W1 - W0) * (m(:) + 1) / 2) * L);
    k  = 0:L-1;
    f  = double(k < wd);
    w  = reshape(f.', [], 1);
end

function y = pwm_rx(r, L, W0, W1)
    f  = reshape(r, L, []).';
    wd = mean(f, 2);
    y  = 2 * (wd - W0) / (W1 - W0) - 1;
    y  = min(max(y, -1), 1);
end

% - PPM (Matched-Filter Position Detection) ---
function w = ppm_tx(m, L, PW, P0, P1)
    N   = numel(m);
    pos = round(P0 + (P1 - P0) * (m(:) + 1) / 2);
    f   = zeros(N, L);
    for k = 0:PW-1
        f(sub2ind([N L], (1:N)', pos + k + 1)) = 1;
    end
    w = reshape(f.', [], 1);
end

function y = ppm_rx(r, L, PW, P0, P1)
    f = reshape(r, L, []).';
    c = conv2(f, ones(1, PW), 'valid');
    [~, idx] = max(c, [], 2);
    pos = idx - 1;
    y   = 2 * (pos - P0) / (P1 - P0) - 1;
    y   = min(max(y, -1), 1);
end

%  PCM (Uniform Quantizer + Bipolar NRZ + Regenerative Repeater Detector) ---
function [bits, w] = pcm_tx(m, NB, L)
    q    = floor((m(:) + 1) / 2 * 2^NB);
    q    = min(max(q, 0), 2^NB - 1);
    B    = mod(floor(q ./ 2.^(NB-1:-1:0)), 2);
    bits = reshape(B.', [], 1);
    w    = repelem(2 * double(bits) - 1, L / NB);
end

function b = pcm_detect(r, spb)
    b = double(mean(reshape(r, spb, []), 1).' > 0);
end

function y = pcm_decode(bits, NB)
    B = reshape(bits, NB, []).';
    q = B * (2.^(NB-1:-1:0)).';
    y = (q + 0.5) / 2^NB * 2 - 1;
end

% - DM (Delta Modulation + Leaky Integrator + LPF) ---
function [bits, w] = dm_tx(mi, delta, spb)
    n    = numel(mi);
    bits = zeros(n, 1);
    yq   = 0;
    for i = 1:n
        if mi(i) >= yq
            bits(i) = 1;
            yq = yq + delta;
        else
            yq = yq - delta;
        end
    end
    w = repelem(2 * double(bits) - 1, spb);
end

function y = dm_rx(bits, delta, R, Fs, leak)
    s  = filter(1, [1, -leak], (2 * bits(:) - 1) * delta);
    h  = fir1(100, 3400 / (Fs * R / 2));
    gd = 50;
    s  = filter(h, 1, [s; zeros(gd, 1)]);
    s  = s(gd + 1:end);
    y  = s(1:R:end);
end
