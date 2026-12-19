function pulse_mod_app
techs = {'PAM','PWM','PPM','PCM','DM'};
Fs = 8000;
S = struct();
S.m = []; S.scale = 1; S.N = 0;
S.TX = cell(1,5); S.RX = cell(1,5); S.REC = cell(1,5); S.RECq = cell(1,5);
S.BER = nan(1,5); S.rate = nan(1,5);
S.player = []; S.recorder = []; S.closing = false;

scr = get(groot,'ScreenSize');
fw = min(1080,scr(3)-60);
fh = min(720,scr(4)-100);
fig = uifigure('Name','Pulse Modulation','Position',[scr(1)+40 scr(2)+70 fw fh]);
fig.CloseRequestFcn = @(~,~) onClose();

g = uigridlayout(fig,[3 2]);
g.ColumnWidth = {260,'1x'};
g.RowHeight = {100,'1x',34};
g.Padding = [12 12 12 12];
g.RowSpacing = 10;
g.ColumnSpacing = 12;

ap = uipanel(g,'Title','Audio');
ap.Layout.Row = 1; ap.Layout.Column = 1;
ag = uigridlayout(ap,[2 2]);
ag.RowHeight = {24,26};
ag.ColumnWidth = {'1x','1x'};
ag.Padding = [8 6 8 6];
ag.RowSpacing = 6;
fileLabel = uilabel(ag,'Text','No audio loaded');
fileLabel.Layout.Row = 1; fileLabel.Layout.Column = [1 2];
lb1 = uibutton(ag,'Text','Load file','ButtonPushedFcn',@(~,~) onLoad());
lb1.Layout.Row = 2; lb1.Layout.Column = 1;
recBtn = uibutton(ag,'Text','Record','ButtonPushedFcn',@(~,~) onRecord());
recBtn.Layout.Row = 2; recBtn.Layout.Column = 2;

sp = uipanel(g,'Title','Parameters');
sp.Layout.Row = 2; sp.Layout.Column = 1;
sg = uigridlayout(sp,[11 2]);
sg.ColumnWidth = {80,'1x'};
sg.RowHeight = repmat({26},1,11);
sg.Padding = [8 8 8 8];
sg.RowSpacing = 4;
snrF = addField(sg,1,'SNR (dB)',9,[0 60],false);
Lf = addField(sg,2,'L',64,[20 512],true);
NBf = addField(sg,3,'NB',8,[2 12],true);
df = addField(sg,4,'delta',0.05,[0.001 1],false);
Rf = addField(sg,5,'R',8,[2 16],true);
W0f = addField(sg,6,'W0',0.1,[0 0.9],false);
W1f = addField(sg,7,'W1',0.9,[0.05 1],false);
PWf = addField(sg,8,'PW',4,[1 64],true);
P0f = addField(sg,9,'P0',2,[0 200],true);
P1f = addField(sg,10,'P1',58,[1 512],true);
db = uibutton(sg,'Text','Defaults','ButtonPushedFcn',@(~,~) onDefaults());
db.Layout.Row = 11; db.Layout.Column = [1 2];

Lf.ValueChangedFcn = @(~,~) updateP1();
PWf.ValueChangedFcn = @(~,~) updateP1();

tg = uitabgroup(g);
tg.Layout.Row = [1 2]; tg.Layout.Column = 2;

axWave = gobjects(1,5); axRec = gobjects(1,5); metricL = gobjects(1,5); tabs = gobjects(1,6);
for k = 1:5
    tabs(k) = uitab(tg,'Title',techs{k});
    pg = uigridlayout(tabs(k),[4 3]);
    pg.RowHeight = {'1x','1x',24,20};
    pg.ColumnWidth = {'1x','1x','1x'};
    pg.Padding = [10 10 10 10];
    pg.RowSpacing = 6;
    axWave(k) = uiaxes(pg); axWave(k).Layout.Row = 1; axWave(k).Layout.Column = [1 3];
    axRec(k) = uiaxes(pg); axRec(k).Layout.Row = 2; axRec(k).Layout.Column = [1 3];
    btn = uibutton(pg,'Text','Play original','ButtonPushedFcn',@(~,~) playOriginal());
    btn.Layout.Row = 3; btn.Layout.Column = 1;
    btn = uibutton(pg,'Text','Play reconstructed','ButtonPushedFcn',@(~,~) playReconstructed(k));
    btn.Layout.Row = 3; btn.Layout.Column = 2;
    btn = uibutton(pg,'Text','Save WAV','ButtonPushedFcn',@(~,~) saveWav(k));
    btn.Layout.Row = 3; btn.Layout.Column = 3;
    metricL(k) = uilabel(pg,'Text','MSE -');
    metricL(k).Layout.Row = 4; metricL(k).Layout.Column = [1 3];
    grid(axWave(k),'on'); grid(axRec(k),'on');
    xlabel(axWave(k),'t (ms)'); ylabel(axWave(k),'amplitude');
    xlabel(axRec(k),'t (s)'); ylabel(axRec(k),'amplitude');
    title(axWave(k),'Transmitted vs received');
    title(axRec(k),'Original vs reconstructed');
end

tabs(6) = uitab(tg,'Title','Comparison');
cg = uigridlayout(tabs(6),[4 2]);
cg.RowHeight = {150,'1x','1x',26};
cg.ColumnWidth = {'1x','1x'};
cg.Padding = [10 10 10 10];
cg.RowSpacing = 6;
cmpT = uitable(cg,'ColumnName',{'Technique','MSE','SNRout (dB)','SQNR (dB)','BER','Rate (kbps)'}, ...
    'Data',[techs(:) repmat({'-'},5,5)],'ColumnWidth',{85,110,110,100,100,110},'RowName',[]);
cmpT.Layout.Row = 1; cmpT.Layout.Column = [1 2];
axMSE = uiaxes(cg); axMSE.Layout.Row = 2; axMSE.Layout.Column = 1;
axSNR = uiaxes(cg); axSNR.Layout.Row = 2; axSNR.Layout.Column = 2;
axBER = uiaxes(cg); axBER.Layout.Row = 3; axBER.Layout.Column = [1 2];
sb = uibutton(cg,'Text','Noise sweep','ButtonPushedFcn',@(~,~) onSweep());
sb.Layout.Row = 4; sb.Layout.Column = [1 2];
grid(axMSE,'on'); grid(axSNR,'on'); grid(axBER,'on');
title(axMSE,'MSE vs SNR'); xlabel(axMSE,'SNR (dB)'); ylabel(axMSE,'MSE');
title(axSNR,'Output SNR vs SNR'); xlabel(axSNR,'SNR (dB)'); ylabel(axSNR,'SNR out (dB)');
title(axBER,'BER vs SNR'); xlabel(axBER,'SNR (dB)'); ylabel(axBER,'BER');

bg = uigridlayout(g,[1 3]);
bg.Layout.Row = 3; bg.Layout.Column = [1 2];
bg.ColumnWidth = {'1x',120,130};
bg.Padding = [0 0 0 0];
bg.ColumnSpacing = 8;
rb = uibutton(bg,'Text','Run','ButtonPushedFcn',@(~,~) onRun());
rb.Layout.Column = 2;
ab = uibutton(bg,'Text','Run all five','ButtonPushedFcn',@(~,~) onRunAll());
ab.Layout.Column = 3;

    function e = addField(parent,row,name,val,lims,isInt)
        lb = uilabel(parent,'Text',name);
        lb.Layout.Row = row; lb.Layout.Column = 1;
        e = uieditfield(parent,'numeric','Value',val,'Limits',lims,'ValueDisplayFormat','%g');
        if isInt
            e.RoundFractionalValues = 'on';
        end
        e.Layout.Row = row; e.Layout.Column = 2;
    end

    function fail(msg)
        uialert(fig,msg,'Error');
    end

    function updateP1()
        val = Lf.Value - PWf.Value - 2;
        val = min(max(val,P1f.Limits(1)),P1f.Limits(2));
        P1f.Value = round(val);
    end

    function v = getParams()
        v.L = round(Lf.Value);
        v.NB = round(NBf.Value);
        v.R = round(Rf.Value);
        v.PW = round(PWf.Value);
        v.P0 = round(P0f.Value);
        v.P1 = round(P1f.Value);
        v.snr = snrF.Value;
        v.delta = df.Value;
        v.W0 = W0f.Value;
        v.W1 = W1f.Value;
    end

    function msg = checkParams(v)
        msg = '';
        if mod(v.L,2) ~= 0
            msg = 'L must be an even number.';
        elseif mod(v.L,v.NB) ~= 0
            msg = 'L must be divisible by NB. Try L = 64.';
        elseif mod(v.L,v.R) ~= 0
            msg = 'L must be divisible by R. Try L = 64.';
        elseif v.W1 <= v.W0
            msg = 'W1 must be larger than W0.';
        elseif v.P1 <= v.P0
            msg = 'P1 must be larger than P0.';
        elseif v.P1 + v.PW > v.L - 1
            msg = 'P1 + PW must be smaller than L.';
        end
    end

    function onLoad()
        [f,p] = uigetfile({'*.wav;*.mp3;*.m4a;*.mp4;*.flac;*.ogg','Audio files'},'Choose a voice file');
        if isequal(f,0)
            return;
        end
        try
            [xx,fs0] = audioread(fullfile(p,f));
        catch err
            fail(['Could not read the file: ' err.message]);
            return;
        end
        clearResults();
        try
            ok = prepareSignal(xx,fs0);
        catch err
            fail(['Could not prepare the signal: ' err.message]);
            return;
        end
        if ok
            fileLabel.Text = sprintf('%s (%.1f s, %d Hz)',f,numel(xx)/fs0,fs0);
        end
    end

    function ok = prepareSignal(xx,fs0)
        ok = false;
        if isempty(xx) || ~isnumeric(xx)
            fail('The file has no audio in it.');
            return;
        end
        if size(xx,2) > 1
            xx = mean(xx,2);
        end
        xx = xx(:);
        if numel(xx) < 1000
            fail('The recording is too short. Use 5 seconds or more.');
            return;
        end
        cut = 3400/(fs0/2);
        if cut >= 1
            cut = 0.99;
        end
        hh = fir1(254,cut);
        xf = filtfilt(hh,1,xx);
        mm = resample(xf,Fs,fs0);
        mm = mm(:);
        sc = max(abs(mm));
        if ~(sc > 0)
            fail('The recording is silent.');
            return;
        end
        S.m = mm/sc; S.scale = sc; S.N = numel(S.m);
        ok = true;
    end

    function onRecord()
        if ~isempty(S.recorder) && isrecording(S.recorder)
            stop(S.recorder);
            return;
        end
        try
            stopPlayer();
            rec = audiorecorder(Fs,16,1);
            rec.StopFcn = @(~,~) finishRecord();
            S.recorder = rec;
            record(rec,10);
            recBtn.Text = 'Stop';
        catch err
            recBtn.Text = 'Record';
            fail(['Could not start the microphone: ' err.message]);
        end
    end

    function finishRecord()
        recBtn.Text = 'Record';
        rec = S.recorder;
        S.recorder = [];
        if isempty(rec) || S.closing
            return;
        end
        xx = getaudiodata(rec);
        if numel(xx) < Fs
            fail('The recording is too short. Record 5 seconds or more.');
            return;
        end
        clearResults();
        try
            ok = prepareSignal(xx,Fs);
        catch err
            fail(['Could not prepare the signal: ' err.message]);
            return;
        end
        if ok
            fileLabel.Text = sprintf('Microphone (%.1f s)',numel(xx)/Fs);
        end
    end

    function onRun()
        if isempty(S.m)
            fail('Load a file or record first.');
            return;
        end
        k = 6;
        for i = 1:6
            if isequal(tabs(i),tg.SelectedTab)
                k = i;
                break;
            end
        end
        if k == 6
            onRunAll();
            return;
        end
        v = getParams();
        msg = checkParams(v);
        if ~isempty(msg)
            fail(msg);
            return;
        end
        try
            runTech(k,v);
        catch err
            fail(['Run failed: ' err.message]);
        end
    end

    function onRunAll()
        if isempty(S.m)
            fail('Load a file or record first.');
            return;
        end
        v = getParams();
        msg = checkParams(v);
        if ~isempty(msg)
            fail(msg);
            return;
        end
        try
            for k = 1:5
                runTech(k,v);
            end
            updateTable();
            tg.SelectedTab = tabs(6);
        catch err
            fail(['Run failed: ' err.message]);
        end
    end

    function runTech(k,v)
        L = v.L; m = S.m; N = S.N;
        sigma = 10^(-v.snr/20);
        chn = @(s) s + sigma*randn(size(s));
        ber = NaN; rate = NaN;
        switch k
            case 1
                tx = pam_tx(m,L); rx = chn(tx);
                y = pam_rx(rx,L); yq = pam_rx(tx,L);
            case 2
                tx = pwm_tx(m,L,v.W0,v.W1); rx = chn(tx);
                y = pwm_rx(rx,L,v.W0,v.W1); yq = pwm_rx(tx,L,v.W0,v.W1);
            case 3
                tx = ppm_tx(m,L,v.PW,v.P0,v.P1); rx = chn(tx);
                y = ppm_rx(rx,L,v.PW,v.P0,v.P1); yq = ppm_rx(tx,L,v.PW,v.P0,v.P1);
            case 4
                [bits,tx] = pcm_tx(m,v.NB,L); rx = chn(tx);
                rb = pcm_detect(rx,L/v.NB);
                y = pcm_decode(rb,v.NB); yq = pcm_decode(bits,v.NB);
                ber = mean(rb ~= bits); rate = Fs*v.NB/1e3;
            case 5
                mi = resample(m,v.R,1);
                [bits,tx] = dm_tx(mi,v.delta,L/v.R); rx = chn(tx);
                rb = pcm_detect(rx,L/v.R);
                yy = dm_rx(rb,v.delta,v.R,Fs); y = yy(1:N);
                yy = dm_rx(bits,v.delta,v.R,Fs); yq = yy(1:N);
                ber = mean(rb ~= bits); rate = Fs*v.R/1e3;
        end
        y = y(:); yq = yq(:);
        S.TX{k} = tx; S.RX{k} = rx; S.REC{k} = y; S.RECq{k} = yq;
        S.BER(k) = ber; S.rate(k) = rate;
        plotWave(k,tx,rx,L);
        plotRecon(k,y,m);
        metricL(k).Text = metricText(k);
        updateTable();
    end

    function txt = metricText(k)
        txt = sprintf('MSE %.3e     SNRout %.2f dB     SQNR %.2f dB     BER %s     Rate %s', ...
            mseOf(S.m,S.REC{k}),sqnrOf(S.m,S.REC{k}),sqnrOf(S.m,S.RECq{k}), ...
            berStr(S.BER(k)),rateStr(S.rate(k)));
    end

    function updateTable()
        d = cell(5,6);
        for k = 1:5
            d{k,1} = techs{k};
            if isempty(S.REC{k})
                d(k,2:6) = {'-'};
            else
                d{k,2} = sprintf('%.3e',mseOf(S.m,S.REC{k}));
                d{k,3} = sprintf('%.2f',sqnrOf(S.m,S.REC{k}));
                d{k,4} = sprintf('%.2f',sqnrOf(S.m,S.RECq{k}));
                d{k,5} = berStr(S.BER(k));
                d{k,6} = rateStr(S.rate(k));
            end
        end
        cmpT.Data = d;
    end

    function plotWave(k,tx,rx,L)
        ax = axWave(k);
        cla(ax);
        n0 = min(round(0.5*S.N),max(1,S.N-10));
        seg = (n0*L+1):min(numel(tx),n0*L+6*L);
        if isempty(seg)
            seg = 1:min(numel(tx),6*L);
        end
        tt = (seg-1)/(Fs*L)*1000;
        plot(ax,tt,tx(seg),'b');
        hold(ax,'on');
        plot(ax,tt,rx(seg),'r');
        hold(ax,'off');
        grid(ax,'on');
        xlabel(ax,'t (ms)'); ylabel(ax,'amplitude');
        title(ax,'Transmitted vs received');
        legend(ax,{'tx','rx'});
    end

    function plotRecon(k,y,m)
        ax = axRec(k);
        cla(ax);
        tt = (0:numel(m)-1)/Fs;
        plot(ax,tt,m,'b');
        hold(ax,'on');
        plot(ax,tt,y,'r');
        hold(ax,'off');
        grid(ax,'on');
        xlabel(ax,'t (s)'); ylabel(ax,'amplitude');
        title(ax,'Original vs reconstructed');
        legend(ax,{'original','reconstructed'});
    end

    function clearResults()
        S.TX = cell(1,5); S.RX = cell(1,5); S.REC = cell(1,5); S.RECq = cell(1,5);
        S.BER = nan(1,5); S.rate = nan(1,5);
        for k = 1:5
            cla(axWave(k)); cla(axRec(k));
            grid(axWave(k),'on'); grid(axRec(k),'on');
            xlabel(axWave(k),'t (ms)'); ylabel(axWave(k),'amplitude');
            xlabel(axRec(k),'t (s)'); ylabel(axRec(k),'amplitude');
            title(axWave(k),'Transmitted vs received');
            title(axRec(k),'Original vs reconstructed');
            metricL(k).Text = 'MSE -';
        end
        cla(axMSE); cla(axSNR); cla(axBER);
        grid(axMSE,'on'); grid(axSNR,'on'); grid(axBER,'on');
        title(axMSE,'MSE vs SNR'); xlabel(axMSE,'SNR (dB)'); ylabel(axMSE,'MSE');
        title(axSNR,'Output SNR vs SNR'); xlabel(axSNR,'SNR (dB)'); ylabel(axSNR,'SNR out (dB)');
        title(axBER,'BER vs SNR'); xlabel(axBER,'SNR (dB)'); ylabel(axBER,'BER');
        cmpT.Data = [techs(:) repmat({'-'},5,5)];
    end

    function onSweep()
        if isempty(S.m)
            fail('Load a file or record first.');
            return;
        end
        v = getParams();
        msg = checkParams(v);
        if ~isempty(msg)
            fail(msg);
            return;
        end
        sw = [0 3 6 9 12 15 20 30];
        MSEs = nan(numel(sw),5); SNRs = nan(numel(sw),5); BERs = nan(numel(sw),2);
        m = S.m; N = S.N; L = v.L;
        mi = resample(m,v.R,1);
        dl = uiprogressdlg(fig,'Title','Noise sweep','Message','Running...','Cancelable','on');
        try
            for i = 1:numel(sw)
                if dl.CancelRequested
                    break;
                end
                dl.Value = i/numel(sw);
                dl.Message = sprintf('SNR = %g dB  (%d of %d)',sw(i),i,numel(sw));
                drawnow;
                sg2 = 10^(-sw(i)/20);
                c = @(s) s + sg2*randn(size(s));
                y = zeros(N,5);
                y(:,1) = pam_rx(c(pam_tx(m,L)),L);
                y(:,2) = pwm_rx(c(pwm_tx(m,L,v.W0,v.W1)),L,v.W0,v.W1);
                y(:,3) = ppm_rx(c(ppm_tx(m,L,v.PW,v.P0,v.P1)),L,v.PW,v.P0,v.P1);
                [b,tx] = pcm_tx(m,v.NB,L); rb = pcm_detect(c(tx),L/v.NB);
                y(:,4) = pcm_decode(rb,v.NB); BERs(i,1) = mean(rb ~= b);
                [b,tx] = dm_tx(mi,v.delta,L/v.R); rb = pcm_detect(c(tx),L/v.R);
                yy = dm_rx(rb,v.delta,v.R,Fs); y(:,5) = yy(1:N); BERs(i,2) = mean(rb ~= b);
                for k = 1:5
                    MSEs(i,k) = mseOf(m,y(:,k));
                    SNRs(i,k) = sqnrOf(m,y(:,k));
                end
            end
            close(dl);
            cla(axMSE); cla(axSNR); cla(axBER);
            semilogy(axMSE,sw,MSEs,'o-'); grid(axMSE,'on');
            title(axMSE,'MSE vs SNR'); xlabel(axMSE,'SNR (dB)'); ylabel(axMSE,'MSE');
            legend(axMSE,techs,'Location','southwest');
            plot(axSNR,sw,SNRs,'o-'); grid(axSNR,'on');
            title(axSNR,'Output SNR vs SNR'); xlabel(axSNR,'SNR (dB)'); ylabel(axSNR,'SNR out (dB)');
            legend(axSNR,techs,'Location','northwest');
            semilogy(axBER,sw,BERs,'o-'); grid(axBER,'on');
            title(axBER,'BER vs SNR'); xlabel(axBER,'SNR (dB)'); ylabel(axBER,'BER');
            legend(axBER,{'PCM','DM'},'Location','southwest');
        catch err
            try
                close(dl);
            catch
            end
            fail(['Sweep failed: ' err.message]);
        end
    end

    function playOriginal()
        if isempty(S.m)
            fail('Load a file or record first.');
            return;
        end
        try
            stopPlayer();
            S.player = audioplayer(S.m,Fs);
            play(S.player);
        catch err
            fail(['Could not play: ' err.message]);
        end
    end

    function playReconstructed(k)
        y = S.REC{k};
        if isempty(y)
            fail('Run this technique first.');
            return;
        end
        try
            stopPlayer();
            y = y(:);
            pk = max(abs(y));
            if pk > 0
                y = y/pk*0.95;
            end
            S.player = audioplayer(y,Fs);
            play(S.player);
        catch err
            fail(['Could not play: ' err.message]);
        end
    end

    function saveWav(k)
        y = S.REC{k};
        if isempty(y)
            fail('Run this technique first.');
            return;
        end
        y = y(:);
        y = y/max(1,max(abs(y)));
        [f,p] = uiputfile('*.wav',['Save ' techs{k}],sprintf('rec_%s.wav',lower(techs{k})));
        if isequal(f,0)
            return;
        end
        try
            audiowrite(fullfile(p,f),y,Fs);
        catch err
            fail(['Could not save: ' err.message]);
        end
    end

    function stopPlayer()
        try
            if ~isempty(S.player) && isvalid(S.player) && isplaying(S.player)
                stop(S.player);
            end
        catch
        end
    end

    function onDefaults()
        snrF.Value = 9;
        Lf.Value = 64; NBf.Value = 8; df.Value = 0.05; Rf.Value = 8;
        W0f.Value = 0.1; W1f.Value = 0.9; PWf.Value = 4; P0f.Value = 2; P1f.Value = 58;
    end

    function onClose()
        S.closing = true;
        try
            stopPlayer();
            if ~isempty(S.recorder) && isrecording(S.recorder)
                stop(S.recorder);
            end
        catch
        end
        delete(fig);
    end
end

function v = mseOf(a,b)
    a = a(:); b = b(:);
    v = mean((a-b).^2);
end

function v = sqnrOf(a,b)
    a = a(:); b = b(:);
    d = sum((a-b).^2);
    if d == 0
        v = Inf;
    else
        v = 10*log10(sum(a.^2)/d);
    end
end

function s = berStr(b)
    if isnan(b)
        s = '-';
    else
        s = sprintf('%.2e',b);
    end
end

function s = rateStr(r)
    if isnan(r)
        s = '-';
    else
        s = sprintf('%.0f',r);
    end
end

function w = pam_tx(m,L)
    a = (m(:)+1)/2;
    f = zeros(numel(m),L); f(:,1:L/2) = repmat(a,1,L/2);
    w = reshape(f.',[],1);
end

function y = pam_rx(r,L)
    f = reshape(r,L,[]).';
    y = 2*mean(f(:,5:L/2-4),2) - 1;
end

function w = pwm_tx(m,L,W0,W1)
    wd = round((W0 + (W1-W0)*(m(:)+1)/2)*L);
    k  = 0:L-1;
    f  = double(k < wd);
    w  = reshape(f.',[],1);
end

function y = pwm_rx(r,L,W0,W1)
    f  = reshape(r,L,[]).' > 0.5;
    wd = sum(f,2)/L;
    y  = 2*(wd - W0)/(W1 - W0) - 1;
    y  = min(max(y,-1),1);
end

function w = ppm_tx(m,L,PW,P0,P1)
    N = numel(m); pos = round(P0 + (P1-P0)*(m(:)+1)/2);
    f = zeros(N,L);
    for k = 0:PW-1
        f(sub2ind([N L],(1:N)',pos+k+1)) = 1;
    end
    w = reshape(f.',[],1);
end

function y = ppm_rx(r,L,PW,P0,P1)
    f = reshape(r,L,[]).';
    c = conv2(f,ones(1,PW),'valid');
    [~,idx] = max(c,[],2); pos = idx - 1;
    y = 2*(pos - P0)/(P1 - P0) - 1;
    y = min(max(y,-1),1);
end

function [bits,w] = pcm_tx(m,NB,L)
    q = floor((m(:)+1)/2 * 2^NB); q = min(max(q,0),2^NB-1);
    B = mod(floor(q ./ 2.^(NB-1:-1:0)),2);
    bits = reshape(B.',[],1);
    w = repelem(double(bits),L/NB);
end

function b = pcm_detect(r,spb)
    b = mean(reshape(r,spb,[]),1).' > 0.5;
    b = double(b);
end

function y = pcm_decode(bits,NB)
    B = reshape(bits,NB,[]).';
    q = B * (2.^(NB-1:-1:0)).';
    y = (q + 0.5)/2^NB*2 - 1;
end

function [bits,w] = dm_tx(mi,delta,spb)
    n = numel(mi); bits = zeros(n,1); yq = 0;
    for i = 1:n
        if mi(i) >= yq
            bits(i) = 1; yq = yq + delta;
        else
            yq = yq - delta;
        end
    end
    w = repelem(double(bits),spb);
end

function y = dm_rx(bits,delta,R,Fs)
    s  = cumsum(2*bits(:) - 1)*delta;
    h  = fir1(100,3400/(Fs*R/2));
    d  = 50;
    s  = filter(h,1,[s; zeros(d,1)]); s = s(d+1:end);
    y  = s(1:R:end);
end
