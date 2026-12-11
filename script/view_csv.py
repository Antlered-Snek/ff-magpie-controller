from pathlib import Path
import matplotlib.pyplot as plt
import pandas as pd

# Configs
	# __file__ -> project/scripts/this_script.py
	# .parents[0] -> project/scripts/
	# .parents[1] -> project/
PROJECT_ROOT = Path(__file__).resolve().parents[1]
DATA_DIR = PROJECT_ROOT / "fft_data"
FILE_NAME = "data.csv"

# Display mode: "plot" (2D chart) or "table" (2D grid)
MODE = "plot"

# Configurable names and labels
WINDOW_TITLE = "FFT Analysis"
PLOT_TITLE = f"{FILE_NAME} in Frequency Domain"
X_LABEL = "Frequenzy (Hz)"
Y_LABEL = "Value"
SERIES_LABELS = None  # e.g., ["Series A", "Series B"] or None to use CSV column names
COLUMN_LABELS = None  # Used in "table" mode; None uses CSV header names



def display_csv_in_pyplot(
    directory: Path,
    file_name: str,
    mode: str = "plot",
    window_title: str = "CSV Viewer",
    plot_title: str | None = None,
    x_label: str | None = None,
    y_label: str | None = None,
    series_labels: list[str] | None = None,
    column_labels: list[str] | None = None,
) -> None:
    csv_path = directory / file_name

    if not csv_path.is_file():
        raise FileNotFoundError(f"CSV file not found: {csv_path}")

    df = pd.read_csv(csv_path)

    if mode == "table":
        headers = column_labels if column_labels is not None else list(df.columns)
        if len(headers) != len(df.columns):
            raise ValueError(
                f"Expected {len(df.columns)} column labels, got {len(headers)}."
            )

        fig_width = max(6.0, len(df.columns) * 1.6)
        fig_height = max(3.0, (len(df) + 1) * 0.45)

        fig, ax = plt.subplots(figsize=(fig_width, fig_height))
        ax.axis("off")

        table = ax.table(
            cellText=df.values,
            colLabels=headers,
            loc="center",
            cellLoc="center",
        )
        table.auto_set_font_size(False)
        table.set_fontsize(10)
        table.scale(1.0, 1.3)
    else:
        fig, ax = plt.subplots(figsize=(8, 5))

        x_data = df.iloc[:, 0]
        y_cols = df.iloc[:, 1:]

        labels = (
            series_labels
            if series_labels is not None
            else [str(col) for col in y_cols.columns]
        )
        if len(labels) != y_cols.shape[1]:
            raise ValueError(
                f"Expected {y_cols.shape[1]} series labels, got {len(labels)}."
            )

        for idx, col_name in enumerate(y_cols.columns):
            ax.plot(x_data, y_cols[col_name], marker="o", label=labels[idx])

        ax.set_xlabel(x_label or str(df.columns[0]))
        ax.set_ylabel(y_label or (labels[0] if len(labels) == 1 else "Value"))
        ax.grid(True, linestyle="--", alpha=0.5)
        ax.legend()

    if fig.canvas.manager is not None:
        fig.canvas.manager.set_window_title(window_title)

    ax.set_title(plot_title or file_name, pad=12, fontsize=12, fontweight="bold")
    plt.tight_layout()
    plt.show()


if __name__ == "__main__":
    display_csv_in_pyplot(
        directory=DATA_DIR,
        file_name=FILE_NAME,
        mode=MODE,
        window_title=WINDOW_TITLE,
        plot_title=PLOT_TITLE,
        x_label=X_LABEL,
        y_label=Y_LABEL,
        series_labels=SERIES_LABELS,
        column_labels=COLUMN_LABELS,
    )