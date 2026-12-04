package com.example.esp32.ui;

import com.example.esp32.model.FallHistoryStore;
import com.example.esp32.model.FallRecord;
import com.example.esp32.model.FallSeverity;

import javax.swing.table.DefaultTableCellRenderer;
import javax.swing.*;
import javax.swing.table.DefaultTableModel;
import java.awt.*;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** Fenêtre « Historique des chutes » : liste enregistrée sur disque, mise à jour en direct. */
public class FallHistoryDialog extends JDialog {

    private static final DateTimeFormatter DATE_FORMAT = DateTimeFormatter.ofPattern("dd/MM/yyyy HH:mm:ss");

    private final FallHistoryStore store;
    private final DefaultTableModel model = new DefaultTableModel(
            new String[]{"Date et heure de la chute", "Événement", "N°", "Probabilité"}, 0) {
        @Override public boolean isCellEditable(int row, int column) { return false; }
    };
    private final JTable table = new JTable(model);
    private final JLabel countLabel = new JLabel(" ");
    private List<FallRecord> shown = new ArrayList<>();   // même ordre que les lignes du tableau

    // Appelé quand l'historique change (même depuis le thread Bluetooth) : on rafraîchit sur le thread Swing
    private final Runnable changeListener = () -> SwingUtilities.invokeLater(this::refresh);

    public FallHistoryDialog(Frame owner, FallHistoryStore store) {
        super(owner, "Historique des chutes", false);
        this.store = store;
        buildUI();
        refresh();

        store.addChangeListener(changeListener);
        addWindowListener(new WindowAdapter() {
            @Override public void windowClosed(WindowEvent e) { store.removeChangeListener(changeListener); }
        });
    }

    private void buildUI() {
        setDefaultCloseOperation(DISPOSE_ON_CLOSE);

        table.setRowHeight(24);
        table.getTableHeader().setReorderingAllowed(false);
        table.setSelectionMode(ListSelectionModel.MULTIPLE_INTERVAL_SELECTION);
        table.getColumnModel().getColumn(0).setPreferredWidth(200);
        table.getColumnModel().getColumn(1).setPreferredWidth(90);
        table.getColumnModel().getColumn(2).setPreferredWidth(50);
        table.getColumnModel().getColumn(3).setPreferredWidth(100);
        table.getColumnModel().getColumn(1).setCellRenderer(new DefaultTableCellRenderer() {
            @Override
            public Component getTableCellRendererComponent(JTable tbl, Object value,
                                                           boolean isSelected, boolean hasFocus,
                                                           int row, int column) {
                Component comp = super.getTableCellRendererComponent(
                        tbl, value, isSelected, hasFocus, row, column);
                if (!isSelected) {
                    FallSeverity sev = (value instanceof FallSeverity fs) ? fs : FallSeverity.UNKNOWN;
                    comp.setForeground(switch (sev) {
                        case FALL_ALERT -> new Color(180, 0, 0);
                        case FALL_OK -> new Color(200, 110, 0);
                        case LOSS_OF_BALANCE -> Color.orange;
                        case UNKNOWN -> Color.GRAY;
                    });
                }
                return comp;
            }
        });

        JScrollPane scroll = new JScrollPane(table);
        scroll.setPreferredSize(new Dimension(620, 300));

        JButton deleteBtn = new JButton("Supprimer la sélection");
        JButton resetBtn = new JButton("Réinitialiser l'historique");
        JButton backBtn = new JButton("Retour à la fenêtre principale");
        deleteBtn.addActionListener(e -> onDeleteSelection());
        resetBtn.addActionListener(e -> onReset());
        backBtn.addActionListener(e -> dispose());

        JPanel left = new JPanel(new FlowLayout(FlowLayout.LEFT, 5, 0));
        left.add(deleteBtn);
        left.add(resetBtn);
        JPanel right = new JPanel(new FlowLayout(FlowLayout.RIGHT, 5, 0));
        right.add(backBtn);
        JPanel buttons = new JPanel(new BorderLayout());
        buttons.add(left, BorderLayout.WEST);
        buttons.add(right, BorderLayout.EAST);

        JPanel root = new JPanel(new BorderLayout(5, 8));
        root.setBorder(BorderFactory.createEmptyBorder(10, 10, 10, 10));
        root.add(countLabel, BorderLayout.NORTH);
        root.add(scroll, BorderLayout.CENTER);
        root.add(buttons, BorderLayout.SOUTH);

        setContentPane(root);
        pack();
        setLocationRelativeTo(getOwner());
    }

    /** Recharge le tableau depuis l'historique. */
    private void refresh() {
        shown = store.all();
        model.setRowCount(0);
        for (FallRecord r : shown) {
            FallSeverity sev = r.severity(); // adapte le nom du getter si différent dans FallRecord
            model.addRow(new Object[]{
                    DATE_FORMAT.format(r.date()),
                    sev,
                    r.id(),
                    String.format(Locale.FRANCE, "%.1f %%", r.probability() * 100)
            });
        }
        countLabel.setText(shown.isEmpty()
                ? "Aucune chute enregistrée."
                : shown.size() + " chute(s) enregistrée(s) (les " + FallHistoryStore.MAX_RECORDS
                + " dernières sont conservées)");
    }

    private void onDeleteSelection() {
        int[] rows = table.getSelectedRows();
        if (rows.length == 0) {
            JOptionPane.showMessageDialog(this, "Sélectionne d'abord une ou plusieurs lignes.");
            return;
        }
        int answer = JOptionPane.showConfirmDialog(this,
                "Supprimer " + rows.length + " chute(s) de l'historique ?",
                "Confirmation", JOptionPane.YES_NO_OPTION);
        if (answer != JOptionPane.YES_OPTION) return;

        List<FallRecord> toRemove = new ArrayList<>();
        for (int row : rows) toRemove.add(shown.get(row));
        try {
            store.remove(toRemove);
        } catch (RuntimeException ex) {
            showError(ex);
        }
    }

    private void onReset() {
        int answer = JOptionPane.showConfirmDialog(this,
                "Effacer tout l'historique des chutes ?\nCette action est définitive.",
                "Réinitialiser l'historique", JOptionPane.YES_NO_OPTION, JOptionPane.WARNING_MESSAGE);
        if (answer != JOptionPane.YES_OPTION) return;
        try {
            store.clear();
        } catch (RuntimeException ex) {
            showError(ex);
        }
    }

    private void showError(RuntimeException ex) {
        JOptionPane.showMessageDialog(this, ex.getMessage(), "Erreur", JOptionPane.ERROR_MESSAGE);
    }
}