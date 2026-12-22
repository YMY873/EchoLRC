package com.lymemm.echolrc;

import android.content.Context;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.widget.BaseAdapter;
import android.widget.Button;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.util.List;

/** 任务卡片适配器。 */
public class TaskAdapter extends BaseAdapter {
    public interface Listener {
        void onEdit(TaskModel task);
        void onExport(TaskModel task);
        void onDelete(TaskModel task);
    }

    private final Context context;
    private final List<TaskModel> tasks;
    private final Listener listener;

    public TaskAdapter(Context context, List<TaskModel> tasks, Listener listener) {
        this.context = Prefs.ui(context);
        this.tasks = tasks;
        this.listener = listener;
    }

    @Override public int getCount() { return tasks.size(); }
    @Override public Object getItem(int position) { return tasks.get(position); }
    @Override public long getItemId(int position) { return tasks.get(position).id; }
    @Override public boolean hasStableIds() { return true; }

    @Override
    public View getView(int position, View convertView, ViewGroup parent) {
        View v = convertView;
        if (v == null) v = LayoutInflater.from(context).inflate(R.layout.item_task, parent, false);
        TaskModel t = tasks.get(position);
        TextView name = v.findViewById(R.id.itemName);
        TextView state = v.findViewById(R.id.itemState);
        TextView message = v.findViewById(R.id.itemMessage);
        ProgressBar progress = v.findViewById(R.id.itemProgress);
        Button edit = v.findViewById(R.id.itemEdit);
        Button export = v.findViewById(R.id.itemExport);
        Button delete = v.findViewById(R.id.itemDelete);

        name.setText(t.displayName);
        message.setText(Prefs.msg(context, t.message == null ? "" : t.message));
        progress.setProgress(Math.max(0, Math.min(100, t.progress)));
        int color = context.getColor(R.color.status_pending);
        switch (t.state) {
            case TaskModel.STATE_RUNNING:
                state.setText(context.getString(R.string.status_running, t.progress));
                color = context.getColor(R.color.status_running);
                break;
            case TaskModel.STATE_DONE:
                state.setText(context.getString(R.string.status_done, LrcUtils.parseLrc(t.lrcText).size()));
                color = context.getColor(R.color.status_done);
                break;
            case TaskModel.STATE_FAILED:
                state.setText(R.string.status_failed);
                color = context.getColor(R.color.status_failed);
                break;
            case TaskModel.STATE_CANCELLED:
                state.setText(R.string.status_cancelled);
                color = context.getColor(R.color.status_cancelled);
                break;
            default:
                state.setText(R.string.status_pending);
        }
        state.setTextColor(color);
        progress.setVisibility(TaskModel.STATE_PENDING.equals(t.state) ? View.GONE : View.VISIBLE);
        boolean hasLyrics = t.lrcText != null && !t.lrcText.isEmpty();
        edit.setEnabled(hasLyrics);
        export.setEnabled(hasLyrics);
        edit.setAlpha(hasLyrics ? 1f : 0.45f);
        export.setAlpha(hasLyrics ? 1f : 0.45f);
        boolean running = TaskModel.STATE_RUNNING.equals(t.state);
        delete.setEnabled(!running);
        delete.setAlpha(running ? 0.4f : 1f);

        edit.setOnClickListener(view -> listener.onEdit(t));
        export.setOnClickListener(view -> listener.onExport(t));
        delete.setOnClickListener(view -> listener.onDelete(t));
        return v;
    }
}
