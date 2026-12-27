function plot_soh()
% Rebuild the README figure from the Samsung 50E validation runs.
here = fileparts(mfilename('fullpath'));
out = fullfile(fileparts(here),'evidence');
csv = fullfile(out,'results.csv');
assert(isfile(csv),'Place plot_soh.m in firmware/validation next to firmware/evidence.');
T = readtable(csv,'TextType','string');
T = T(T.version=="v5" & T.split=="val",:);

kind = ["measured_32","measured_22","measured_22","light","steps","fast","mid","pauses"];
temp = [23 23 10 23 23 23 23 23];
mae = zeros(1,8);
n = zeros(1,8);
for k = 1:numel(kind)
    err = T.error_pp(T.kind==kind(k) & T.temp==temp(k));
    assert(~isempty(err) && all(isfinite(err)), 'Missing error data for %s at %g C.',char(kind(k)),temp(k));
    n(k) = numel(err);
    mae(k) = mean(abs(err));
end
disp(table(kind',temp',n',mae','VariableNames',{'Profile','Temperature_C','Runs','MAE_pp'}));

deg = char(176);
labels = {['0.245 A, 23' deg 'C'],['4.9 A, 23' deg 'C'],['4.9 A, 10' deg 'C'], ...
    'Light loads','3 min steps','9 s steps','Mid-cycle start','With pauses'};
fig = figure('Color','w','Units','pixels','Position',[80 80 1020 560], ...
    'Name','Mean absolute SOH error','NumberTitle','off','InvertHardcopy','off');
ax = axes('Parent',fig,'Position',[.205 .145 .745 .745],'Color','w', ...
    'XColor','k','YColor','k','FontSize',12,'Box','on','LineWidth',.9);
hold(ax,'on');
y = [9 8 7 5 4 3 2 1];
a = barh(ax,y(1:3),mae(1:3),.65,'FaceColor',[0 .447 .741],'EdgeColor','none');
b = barh(ax,y(4:8),mae(4:8),.65,'FaceColor',[.85 .325 .098],'EdgeColor','none');
set(ax,'YTick',fliplr(y),'YTickLabel',fliplr(labels),'YLim',[.35 9.7], ...
    'XLim',[0 3.2],'XTick',0:.5:3,'XGrid','on','GridColor',[.2 .2 .2], ...
    'GridAlpha',.18,'TickDir','out','TickLabelInterpreter','none');
for k = 1:numel(y)
    text(ax,mae(k)+.045,y(k),sprintf('%.2f',mae(k)), ...
        'VerticalAlignment','middle','FontSize',11,'Color','k');
end
xlabel(ax,'Mean absolute error (percentage points)','Color','k');
title(ax,'Mean absolute SOH error','Color','k','FontSize',15);
lg = legend(ax,[a b],{'Measured discharges','Simulated loads'}, ...
    'Orientation','horizontal','Box','off','TextColor','k','FontSize',11);
lg.Units = 'normalized';
pos = lg.Position;
lg.Position = [.5775-pos(3)/2 .145+.745*(6-.35)/9.35-pos(4)/2 pos(3:4)];
set(fig,'PaperPositionMode','auto');
drawnow;
print(fig,fullfile(out,'SOH-v5.png'),'-dpng','-r220');
print(fig,fullfile(out,'SOH-v5.svg'),'-dsvg','-painters');
fprintf('Saved SOH-v5.png and SOH-v5.svg in %s\n',out);
end
