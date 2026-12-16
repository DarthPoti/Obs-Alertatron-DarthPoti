/*
 * Alertatron by DarthPoti - panel de alertas (Qt)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Un solo panel para todo: una pestana por plataforma con la lista de
 * eventos (casillas), el disenador de cada alerta con vista previa y Probar,
 * mas General (pausar, saltar, fuente) e Historial (Repetir). Solo habla con
 * el nucleo por struct alt_core_api (ver ui-api.h).
 */
#include "ui-api.h"
#include <QApplication>
#include <QButtonGroup>
#include <QIcon>
#include <QToolButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <cstring>
#include <cstdio>

namespace {

const alt_core_api *A = nullptr;

QString u8(const char *s)
{
	return QString::fromUtf8(s ? s : "");
}

QString T(const char *key)
{
	return u8(A->text(key));
}

void copy_to(char *dst, size_t n, const QString &s)
{
	QByteArray b = s.toUtf8();
	std::snprintf(dst, n, "%s", b.constData());
}

const char *kSheet =
	"QDialog{background:#0d1117;color:#e6edf3;}"
	"QLabel{color:#e6edf3;}"
	"QLabel#hint{color:#7d8896;}"
	"QLabel#warn{color:#e0a050;}"
	"QTabWidget::pane{border:1px solid #263041;border-radius:8px;top:-1px;}"
	"QTabBar::tab{background:#11161d;color:#b6c2cf;padding:8px 18px;border:1px solid #263041;"
	"border-bottom:none;border-top-left-radius:6px;border-top-right-radius:6px;margin-right:2px;}"
	"QTabBar::tab:selected{background:#1b2533;color:#ffffff;border-color:#4f80d1;}"
	"QListWidget,QTableWidget,QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox{background:#11161d;"
	"color:#e6edf3;border:1px solid #263041;border-radius:6px;padding:4px;}"
	"QListWidget::item:selected{background:#1f3a66;}"
	"QHeaderView::section{background:#11161d;color:#7d8896;border:none;padding:6px;}"
	"QPushButton{background:#1b2533;color:#e6edf3;border:1px solid #33435a;border-radius:6px;padding:6px 14px;}"
	"QPushButton:hover{border-color:#4f80d1;}"
	"QPushButton#primary{background:#1f3a66;border-color:#4f80d1;font-weight:bold;}"
	"QPushButton#danger{border-color:#c43b3b;}"
	"QPushButton:checked{background:#c43b3b;border-color:#e05a68;}"
	"QLabel#ok{background:#10241a;border:1px solid #3fae6a;border-radius:8px;padding:10px;}"
	"QFrame#banner{background:#2a1c10;border:1px solid #e0a050;border-radius:8px;}";

/* Valor de la condicion: en "nivel de sub" el 4 se ve como Prime */
class ValueSpin : public QSpinBox {
public:
	using QSpinBox::QSpinBox;
	bool tier = false;

protected:
	QString textFromValue(int v) const override
	{
		return tier && v == ALT_TIER_PRIME ? QString("Prime") : QSpinBox::textFromValue(v);
	}
	int valueFromText(const QString &t) const override
	{
		return tier && t.trimmed().compare("Prime", Qt::CaseInsensitive) == 0 ? ALT_TIER_PRIME
											: QSpinBox::valueFromText(t);
	}
	QValidator::State validate(QString &t, int &pos) const override
	{
		if (tier && QString("Prime").startsWith(t.trimmed(), Qt::CaseInsensitive) && !t.trimmed().isEmpty())
			return t.trimmed().length() == 5 ? QValidator::Acceptable : QValidator::Intermediate;
		return QSpinBox::validate(t, pos);
	}
};

/* ---------- vista previa (dibujo aproximado de la plantilla) ---------- */

class Preview : public QWidget {
public:
	explicit Preview(QWidget *p) : QWidget(p) { setMinimumSize(300, 170); }
	void set(const QString &title, const QString &text, const QString &image)
	{
		title_ = title;
		text_ = text;
		image_ = image;
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter g(this);
		g.setRenderHint(QPainter::Antialiasing);
		g.fillRect(rect(), QColor(0x1a, 0x1f, 0x27));
		for (int y = 0; y < height(); y += 20)
			for (int x = (y / 20) % 2 * 20; x < width(); x += 40)
				g.fillRect(x, y, 20, 20, QColor(0x22, 0x28, 0x31));
		const int pw = width() - 40, ph = 96;
		const int x = 20, y = height() - ph - 24;
		if (!image_.isEmpty()) {
			QPixmap px(image_);
			if (!px.isNull())
				g.drawPixmap(QRect(width() / 2 - 40, y - 86, 80, 80), px.scaled(80, 80, Qt::KeepAspectRatio));
		}
		QColor blue(0x4f, 0x80, 0xd1), red(0xc4, 0x3b, 0x3b);
		g.fillRect(x, y, pw, ph, QColor(0x11, 0x16, 0x1d, 230));
		g.fillRect(x, y, pw, 2, blue);
		g.fillRect(x, y + ph - 2, pw, 2, blue);
		g.fillRect(x, y, 5, ph, red);
		g.setPen(QPen(blue, 2));
		const int L = 12, o = 5;
		g.drawLine(x - o, y - o, x - o + L, y - o);
		g.drawLine(x - o, y - o, x - o, y - o + L);
		g.drawLine(x + pw + o, y - o, x + pw + o - L, y - o);
		g.drawLine(x + pw + o, y - o, x + pw + o, y - o + L);
		g.drawLine(x - o, y + ph + o, x - o + L, y + ph + o);
		g.drawLine(x - o, y + ph + o, x - o, y + ph + o - L);
		g.drawLine(x + pw + o, y + ph + o, x + pw + o - L, y + ph + o);
		g.drawLine(x + pw + o, y + ph + o, x + pw + o, y + ph + o - L);
		QFont f = font();
		f.setBold(true);
		f.setPointSizeF(9);
		g.setFont(f);
		g.setPen(QColor(0x50, 0xa0, 0xe0));
		g.drawText(QRect(x + 18, y + 10, pw - 24, 20), Qt::AlignLeft, "> " + title_);
		f.setPointSizeF(17);
		g.setFont(f);
		g.setPen(Qt::white);
		g.drawText(QRect(x + 18, y + 34, pw - 24, 40), Qt::AlignLeft | Qt::AlignVCenter,
			   g.fontMetrics().elidedText(text_, Qt::ElideRight, pw - 30));
	}

private:
	QString title_, text_, image_;
};

QString sample(QString s, qlonglong amount = 500, int tier = 1, int months = 12, const QString &detail = QString())
{
	s.replace("{usuario}", "DarthPoti");
	s.replace("{cantidad}", QString::number(amount));
	s.replace("{nivel}", tier == ALT_TIER_PRIME ? QString("Prime") : QString::number(tier));
	s.replace("{meses}", QString::number(months));
	s.replace("{mensaje}", T("Prueba.Mensaje"));
	s.replace("{detalle}", detail.isEmpty() ? T("Prueba.Detalle") : detail);
	return s;
}


/* ---------- alertas prefabricadas (diseno de Patricia) ---------- */

class PrefabDialog : public QDialog {
public:
	QString tpl, chr;
	bool all = false;

	PrefabDialog(QWidget *parent, const QString &cur_tpl, const QString &cur_chr) : QDialog(parent)
	{
		tpl = cur_tpl;
		chr = cur_chr;
		setWindowTitle(T("Prefab.Titulo"));
		setStyleSheet(kSheet + QString("QToolButton{background:#11161d;color:#e6edf3;border:1px solid #263041;"
						 "border-radius:8px;padding:8px;}"
						 "QToolButton:checked{border:2px solid #4f80d1;background:#152033;}"));
		auto *v = new QVBoxLayout(this);
		auto *h = new QLabel(T("Prefab.Ayuda"), this);
		h->setObjectName("hint");
		h->setWordWrap(true);
		v->addWidget(h);
		auto *g = new QGridLayout();
		v->addLayout(g);
		int col = 0, row = 0;
		auto card = [&](const QString &id, const QString &name, const QString &sub, bool panel) {
			auto *b = new QToolButton(this);
			b->setCheckable(true);
			b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
			b->setIconSize(panel ? QSize(260, 76) : QSize(140, 105));
			b->setMinimumSize(290, 160);
			char path[1024];
			QString rel = "prefab/" + (id.isEmpty() ? QString("ninguno") : id) + ".png";
			QByteArray rb = rel.toUtf8();
			if (A->data_path(rb.constData(), path, sizeof(path)))
				b->setIcon(QIcon(u8(path)));
			b->setText(name + "\n" + sub);
			b->setChecked(panel ? id == tpl : id == chr);
			(panel ? panels_ : chars_)->addButton(b);
			b->setProperty("pid", id);
			g->addWidget(b, row, col);
			if (++col == 5) {
				col = 0;
				row++;
			}
		};
		panels_ = new QButtonGroup(this);
		chars_ = new QButtonGroup(this);
		for (int i = 0;; i++) {
			char id[64], name[128];
			if (!A->template_at(i, id, sizeof(id), name, sizeof(name)))
				break;
			card(u8(id), u8(name), T("Prefab.Panel"), true);
		}
		if (col) { /* los personajes empiezan fila */
			col = 0;
			row++;
		}
		for (int i = 0;; i++) {
			char id[64], name[128];
			if (!A->character_at(i, id, sizeof(id), name, sizeof(name)))
				break;
			card(u8(id), u8(name), i == 0 ? T("Prefab.SinPersonaje") : T("Prefab.PersonajeSub"), false);
		}
		sel_ = new QLabel(this);
		sel_->setObjectName("hint");
		auto *bh = new QHBoxLayout();
		auto *cancel = new QPushButton(T("Prefab.Cancelar"), this);
		auto *base = new QPushButton(T("Prefab.ComoBase"), this);
		auto *asis = new QPushButton(T("Prefab.TalCual"), this);
		asis->setObjectName("primary");
		base->setToolTip(T("Prefab.ComoBaseAyuda"));
		asis->setToolTip(T("Prefab.TalCualAyuda"));
		bh->addWidget(sel_, 1);
		bh->addWidget(cancel);
		bh->addWidget(base);
		bh->addWidget(asis);
		v->addLayout(bh);
		auto upd = [this] {
			if (panels_->checkedButton())
				tpl = panels_->checkedButton()->property("pid").toString();
			if (chars_->checkedButton())
				chr = chars_->checkedButton()->property("pid").toString();
			QString pn = panels_->checkedButton() ? panels_->checkedButton()->text().section('\n', 0, 0) : "";
			QString cn = chars_->checkedButton() ? chars_->checkedButton()->text().section('\n', 0, 0) : "";
			sel_->setText(T("Prefab.Seleccionado").arg(pn, cn));
		};
		connect(panels_, &QButtonGroup::buttonClicked, this, upd);
		connect(chars_, &QButtonGroup::buttonClicked, this, upd);
		upd();
		connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
		connect(base, &QPushButton::clicked, this, [this] {
			all = false;
			accept();
		});
		connect(asis, &QPushButton::clicked, this, [this] {
			all = true;
			accept();
		});
	}

private:
	QButtonGroup *panels_, *chars_;
	QLabel *sel_;
};

/* ---------- pestana de una plataforma ---------- */

/* Disenador: se edita el diseno base o una variacion (cada una con su
 * diseno completo y su condicion, como en StreamElements). */
class PlatformTab : public QWidget {
public:
	PlatformTab(int platform, QWidget *parent) : QWidget(parent), p_(platform)
	{
		auto *v = new QVBoxLayout(this);
		/* hasta 4 cuentas por plataforma: todas a la misma cola */
		auto *sel = new QHBoxLayout();
		acct_ = new QComboBox(this);
		for (int i = 0; i < ALT_MAX_CUENTAS; i++)
			acct_->addItem(T("Panel.Cuenta").arg(i + 1));
		acct_->setToolTip(T("Panel.CuentasAyuda"));
		acct_->setMinimumContentsLength(22);
		acct_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		auto *acct_hint = new QLabel(T("Panel.CuentasAyuda"), this);
		acct_hint->setObjectName("hint");
		acct_hint->setWordWrap(true);
		sel->addWidget(acct_);
		sel->addWidget(acct_hint, 1);
		v->addLayout(sel);
		connect(acct_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
			if (i < 0 || i == acc_)
				return;
			save_fields();
			acc_ = i;
			load_fields();
			refresh_status();
		});
		auto *acc = new QHBoxLayout();
		status_ = new QLabel(this);
		status_->setWordWrap(true);
		status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
		login_ = new QPushButton(T("Panel.Conectar"), this);
		login_->setObjectName("primary");
		logout_ = new QPushButton(T("Panel.Desconectar"), this);
		acc->addWidget(status_, 1);
		acc->addWidget(login_);
		acc->addWidget(logout_);
		v->addLayout(acc);
		connect(login_, &QPushButton::clicked, this, [this] {
			save_fields();
			A->account_login(slot());
			refresh_status();
		});
		connect(logout_, &QPushButton::clicked, this, [this] {
			A->account_logout(slot());
			refresh_status();
		});

		/* Kick, YouTube y TikTok: canal (o direccion de TikFinity) y aviso */
		if (p_ != 0) {
			auto *fg = new QGridLayout();
			static const char *lab[] = {"", "Panel.KickCanal", "Panel.YouTubeCanal", "Panel.TikTokDireccion"};
			static const char *ej[] = {"", "Panel.KickCanalEj", "Panel.YouTubeCanalEj", "Panel.TikTokDireccionEj"};
			static const char *av[] = {"", "Panel.KickAviso", "Panel.YouTubeAviso", "Panel.TikTokAviso10"};
			char buf[512];
			chan_ = new QLineEdit(this);
			chan_->setPlaceholderText(T(ej[p_]));
			A->plat_get(slot(), 0, buf, sizeof(buf));
			chan_->setText(u8(buf));
			fg->addWidget(new QLabel(T(lab[p_]), this), 0, 0);
			fg->addWidget(chan_, 0, 1);
			connect(chan_, &QLineEdit::editingFinished, this, [this] { save_fields(); });
			connect(chan_, &QLineEdit::returnPressed, this, [this] {
				save_fields();
				if (!A->account_active(slot()))
					A->account_login(slot());
				refresh_status();
			});
			if (p_ == 2) {
				key_ = new QLineEdit(this);
				key_->setEchoMode(QLineEdit::PasswordEchoOnEdit);
				key_->setPlaceholderText(T("Panel.YouTubeClaveEj"));
				A->plat_get(slot(), 1, buf, sizeof(buf));
				key_->setText(u8(buf));
				fg->addWidget(new QLabel(T("Panel.YouTubeClave"), this), 1, 0);
				fg->addWidget(key_, 1, 1);
				connect(key_, &QLineEdit::editingFinished, this, [this] { save_fields(); });
			}
			fg->setColumnStretch(1, 1);
			v->addLayout(fg);
			auto *note = new QLabel(T(av[p_]), this);
			note->setWordWrap(true);
			note->setObjectName("hint");
			v->addWidget(note);
		}

		for (int k = 0; k < 64; k++) {
			char lab[128];
			if (!A->kind_supported(p_, k))
				continue;
			A->kind_label_on(p_, k, lab, sizeof(lab));
			kinds_.push_back(k);
			labels_.push_back(u8(lab));
		}
		if (kinds_.isEmpty()) {
			auto *soon = new QLabel(p_ == 3 ? T("Panel.TikTokAviso") : T("Panel.ProximamenteLargo"), this);
			soon->setWordWrap(true);
			soon->setObjectName("hint");
			v->addWidget(soon);
			v->addStretch(1);
			login_->setEnabled(false);
			logout_->setEnabled(false);
			return;
		}

		auto *split = new QSplitter(this);
		v->addWidget(split, 1);

		/* izquierda: eventos con casilla */
		auto *left = new QWidget(split);
		auto *lv = new QVBoxLayout(left);
		lv->setContentsMargins(0, 0, 0, 0);
		auto *lt = new QLabel(T("Panel.Eventos"), left);
		lt->setObjectName("hint");
		lv->addWidget(lt);
		list_ = new QListWidget(left);
		for (int i = 0; i < kinds_.size(); i++) {
			auto *it = new QListWidgetItem(labels_[i], list_);
			alt_alert_cfg c;
			A->get_cfg(p_, kinds_[i], &c);
			it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
			it->setCheckState(c.enabled ? Qt::Checked : Qt::Unchecked);
		}
		lv->addWidget(list_, 1);
		auto *hint = new QLabel(T("Panel.CasillasAyuda"), left);
		hint->setObjectName("hint");
		hint->setWordWrap(true);
		lv->addWidget(hint);

		/* centro: disenador */
		auto *mid = new QWidget(split);
		auto *g = new QGridLayout(mid);
		int r = 0;
		auto add = [&](const char *key, QWidget *w) {
			auto *l = new QLabel(T(key), mid);
			g->addWidget(l, r, 0);
			g->addWidget(w, r++, 1);
			return l;
		};

		/* que diseno se edita: base o variacion */
		auto *dh = new QHBoxLayout();
		design_ = new QComboBox(mid);
		auto *vadd = new QPushButton(T("Panel.AnadirVariacion"), mid);
		vdel_ = new QPushButton(T("Panel.QuitarVariacion"), mid);
		vdel_->setObjectName("danger");
		dh->addWidget(design_, 1);
		dh->addWidget(vadd);
		dh->addWidget(vdel_);
		g->addWidget(new QLabel(T("Panel.Diseno"), mid), r, 0);
		g->addLayout(dh, r++, 1);
		auto *vh = new QLabel(T("Panel.VariacionesAyuda"), mid);
		vh->setObjectName("hint");
		vh->setWordWrap(true);
		g->addWidget(vh, r++, 1);

		/* condicion de la variacion */
		cond_box_ = new QWidget(mid);
		auto *ch = new QHBoxLayout(cond_box_);
		ch->setContentsMargins(0, 0, 0, 0);
		cond_ = new QComboBox(cond_box_);
		value_ = new ValueSpin(cond_box_);
		value_->setRange(0, 100000000);
		ch->addWidget(cond_, 1);
		ch->addWidget(value_);
		cond_label_ = add("Panel.Condicion", cond_box_);

		tpl_ = new QComboBox(mid);
		for (int i = 0;; i++) {
			char id[64], name[128];
			if (!A->template_at(i, id, sizeof(id), name, sizeof(name)))
				break;
			tpl_->addItem(u8(name), u8(id));
		}
		add("Panel.Plantilla", tpl_);
		char_ = new QComboBox(mid);
		for (int i = 0;; i++) {
			char id[64], name[128];
			if (!A->character_at(i, id, sizeof(id), name, sizeof(name)))
				break;
			char_->addItem(u8(name), u8(id));
		}
		add("Panel.Personaje", char_);
		title_ = new QLineEdit(mid);
		add("Panel.Titulo", title_);
		text_ = new QLineEdit(mid);
		add("Panel.Texto", text_);
		auto *vars = new QLabel(T("Panel.Variables"), mid);
		vars->setObjectName("hint");
		vars->setWordWrap(true);
		g->addWidget(vars, r++, 1);
		image_ = file_row(mid, g, r++, "Panel.Imagen", "Panel.FiltroImagen");
		sound_ = file_row(mid, g, r++, "Panel.Sonido", "Panel.FiltroSonido");
		volume_ = new QSlider(Qt::Horizontal, mid);
		volume_->setRange(0, 100);
		add("Panel.Volumen", volume_);
		dur_ = new QDoubleSpinBox(mid);
		dur_->setRange(2.0, 30.0);
		dur_->setSingleStep(0.5);
		dur_->setSuffix(" s");
		add("Panel.Duracion", dur_);
		min_ = new QSpinBox(mid);
		min_->setRange(0, 100000000);
		min_label_ = add("Panel.Minimo", min_);
		g->setRowStretch(r, 1);

		/* derecha: vista previa y botones */
		auto *right = new QWidget(split);
		auto *rv = new QVBoxLayout(right);
		auto *pt = new QLabel(T("Panel.VistaPrevia"), right);
		pt->setObjectName("hint");
		rv->addWidget(pt);
		preview_ = new Preview(right);
		rv->addWidget(preview_, 1);
		auto *test = new QPushButton(T("Panel.Probar"), right);
		test->setObjectName("primary");
		auto *copy = new QPushButton(T("Panel.CopiarDiseno"), right);
		auto *prefab = new QPushButton(T("Panel.Prefabricadas"), right);
		rv->addWidget(test);
		rv->addWidget(copy);
		rv->addWidget(prefab);
		connect(prefab, &QPushButton::clicked, this, [this] { open_prefab(); });
		connect(test, &QPushButton::clicked, this, [this] {
			save_now();
			if (cur_ >= 0)
				A->test_alert(p_, kinds_[cur_], sel_ < 0 ? 0 : sel_ + 1);
		});
		connect(copy, &QPushButton::clicked, this, [this, copy] { copy_menu(copy); });

		left->setMinimumWidth(250);
		split->setStretchFactor(0, 2);
		split->setStretchFactor(1, 4);
		split->setStretchFactor(2, 3);

		save_timer_.setSingleShot(true);
		save_timer_.setInterval(400);
		connect(&save_timer_, &QTimer::timeout, this, [this] { save_now(); });

		connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
			save_now();
			load(row);
		});
		connect(list_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
			int row = list_->row(it);
			if (row < 0 || loading_)
				return;
			if (row == cur_) {
				cfg_.enabled = it->checkState() == Qt::Checked;
				A->set_cfg(p_, kinds_[row], &cfg_);
				return;
			}
			alt_alert_cfg c;
			A->get_cfg(p_, kinds_[row], &c);
			c.enabled = it->checkState() == Qt::Checked;
			A->set_cfg(p_, kinds_[row], &c);
		});
		connect(design_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
			if (loading_)
				return;
			store_editor();
			sel_ = design_->itemData(i).toInt();
			show_design();
		});
		connect(vadd, &QPushButton::clicked, this, [this] { add_variation(); });
		connect(vdel_, &QPushButton::clicked, this, [this] { remove_variation(); });
		connect(cond_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
			cond_changed();
			changed();
		});
		connect(value_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this] {
			rename_designs();
			update_preview();
			changed();
		});
		for (QLineEdit *e : {title_, text_})
			connect(e, &QLineEdit::textChanged, this, [this] { changed(); });
		connect(tpl_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { changed(); });
		connect(char_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { changed(); });
		connect(volume_, &QSlider::valueChanged, this, [this] { changed(); });
		connect(dur_, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this] { changed(); });
		connect(min_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this] { changed(); });
		list_->setCurrentRow(0);
		/* pruebas automaticas: evento y diseno iniciales */
		if (qEnvironmentVariableIsSet("ALERTATRON_EVENTO"))
			list_->setCurrentRow(qEnvironmentVariableIntValue("ALERTATRON_EVENTO"));
		if (qEnvironmentVariableIsSet("ALERTATRON_DISENO"))
			design_->setCurrentIndex(qEnvironmentVariableIntValue("ALERTATRON_DISENO"));
		if (qEnvironmentVariableIsSet("ALERTATRON_PREFAB") && p_ == 0)
			QTimer::singleShot(800, this, [this] { open_prefab(); });
	}

	void save_fields()
	{
		if (chan_)
			A->plat_set(slot(), 0, chan_->text().trimmed().toUtf8().constData());
		if (key_)
			A->plat_set(slot(), 1, key_->text().trimmed().toUtf8().constData());
	}

	int slot() const { return ALT_UI_SLOT(p_, acc_); }

	void load_fields()
	{
		char buf[512];
		if (chan_) {
			A->plat_get(slot(), 0, buf, sizeof(buf));
			chan_->setText(u8(buf));
		}
		if (key_) {
			A->plat_get(slot(), 1, buf, sizeof(buf));
			key_->setText(u8(buf));
		}
	}

	/* nombre de cada cuenta en el desplegable ("Cuenta 2 · darthpoti") */
	void refresh_accounts()
	{
		char buf[256];
		for (int i = 0; i < ALT_MAX_CUENTAS && i < acct_->count(); i++) {
			A->account_name(ALT_UI_SLOT(p_, i), buf, sizeof(buf));
			QString t = T("Panel.Cuenta").arg(i + 1);
			if (buf[0])
				t += QString::fromUtf8(" · ") + u8(buf);
			if (A->account_active(ALT_UI_SLOT(p_, i)))
				t += QString::fromUtf8(" ●");
			if (acct_->itemText(i) != t)
				acct_->setItemText(i, t);
		}
	}

	void refresh_status()
	{
		refresh_accounts();
		char buf[512];
		bool warn = A->account_status(slot(), buf, sizeof(buf));
		status_->setText(u8(buf));
		status_->setObjectName(warn ? "warn" : "");
		status_->style()->unpolish(status_);
		status_->style()->polish(status_);
		bool con = p_ == 0 ? A->account_connected(slot()) : A->account_active(slot());
		if (!kinds_.isEmpty()) {
			login_->setVisible(!con);
			logout_->setVisible(con);
		}
	}

private:
	static const char *cond_key(int c)
	{
		static const char *k[] = {"Panel.CondMinimo", "Panel.CondExacta", "Panel.CondAzar", "Panel.CondNivel",
					  "Panel.CondMeses"};
		return c >= 0 && c < ALT_VC_COUNT ? k[c] : k[0];
	}

	QLineEdit *file_row(QWidget *parent, QGridLayout *g, int row, const char *label, const char *filter)
	{
		g->addWidget(new QLabel(T(label), parent), row, 0);
		auto *h = new QHBoxLayout();
		auto *e = new QLineEdit(parent);
		e->setReadOnly(true);
		e->setPlaceholderText(T("Panel.DeLaPlantilla"));
		auto *pick = new QPushButton(T("Panel.Elegir"), parent);
		auto *clear = new QPushButton(T("Panel.Quitar"), parent);
		h->addWidget(e, 1);
		h->addWidget(pick);
		h->addWidget(clear);
		g->addLayout(h, row, 1);
		QString f = T(filter);
		connect(pick, &QPushButton::clicked, this, [this, e, f] {
			QString path = QFileDialog::getOpenFileName(this, T("Panel.Elegir"), QString(), f);
			if (path.isEmpty())
				return;
			char out[512];
			QByteArray b = path.toUtf8();
			/* se copia a la carpeta de Alertatron: no se pierde si mueves el original */
			if (A->import_file(b.constData(), out, sizeof(out)))
				e->setText(u8(out));
			changed();
		});
		connect(clear, &QPushButton::clicked, this, [this, e] {
			e->clear();
			changed();
		});
		return e;
	}

	alt_look *edited() { return sel_ < 0 ? &cfg_.look : &cfg_.var[sel_].look; }

	QString design_name(int slot) const
	{
		const alt_variation &v = cfg_.var[slot];
		QString c = T(cond_key(v.cond));
		if (v.cond == ALT_VC_RANDOM)
			return T("Panel.VariacionN").arg(slot + 1) + " · " + c + " " + QString::number((qlonglong)v.value) + " %";
		if (v.cond == ALT_VC_TIER && v.value == ALT_TIER_PRIME)
			return T("Panel.VariacionN").arg(slot + 1) + " · " + c + " Prime";
		return T("Panel.VariacionN").arg(slot + 1) + " · " + c + " " + QString::number((qlonglong)v.value);
	}

	void rename_designs()
	{
		if (loading_ || sel_ < 0)
			return;
		cfg_.var[sel_].cond = cond_->currentData().toInt();
		cfg_.var[sel_].value = value_->value();
		int i = design_->findData(sel_);
		if (i >= 0)
			design_->setItemText(i, design_name(sel_));
	}

	void load(int row)
	{
		cur_ = row;
		if (row < 0)
			return;
		A->get_cfg(p_, kinds_[row], &cfg_);
		sel_ = -1;
		fill_designs();
		show_design();
	}

	void fill_designs()
	{
		loading_ = true;
		design_->clear();
		design_->addItem(T("Panel.DisenoBase"), -1);
		for (int i = 0; i < ALT_MAX_VARIATIONS; i++)
			if (cfg_.var[i].used)
				design_->addItem(design_name(i), i);
		int idx = design_->findData(sel_);
		design_->setCurrentIndex(idx < 0 ? 0 : idx);
		if (idx < 0)
			sel_ = -1;
		loading_ = false;
	}

	/* rellena el formulario con el diseno elegido */
	void show_design()
	{
		loading_ = true;
		const int k = kinds_[cur_];
		const alt_look &l = *edited();
		int ti = tpl_->findData(u8(l.tpl));
		tpl_->setCurrentIndex(ti < 0 ? 0 : ti);
		int chi = char_->findData(u8(l.character));
		char_->setCurrentIndex(chi < 0 ? 0 : chi);
		title_->setText(u8(l.title));
		text_->setText(u8(l.text));
		image_->setText(u8(l.image));
		sound_->setText(u8(l.sound));
		volume_->setValue(l.volume);
		dur_->setValue(l.duration_ms / 1000.0);
		min_->setValue((int)cfg_.min_amount);
		bool amount = A->var_cond_supported(k, ALT_VC_MIN_AMOUNT);
		min_->setVisible(sel_ < 0 && amount);
		min_label_->setVisible(sel_ < 0 && amount);
		cond_box_->setVisible(sel_ >= 0);
		cond_label_->setVisible(sel_ >= 0);
		vdel_->setEnabled(sel_ >= 0);
		cond_->clear();
		if (sel_ >= 0) {
			for (int c = 0; c < ALT_VC_COUNT; c++)
				if (A->var_cond_supported(k, c))
					cond_->addItem(T(cond_key(c)), c);
			int ci = cond_->findData(cfg_.var[sel_].cond);
			cond_->setCurrentIndex(ci < 0 ? 0 : ci);
			value_->setValue((int)cfg_.var[sel_].value);
		}
		loading_ = false;
		cond_changed();
		update_preview();
	}

	void cond_changed()
	{
		if (sel_ < 0)
			return;
		int c = cond_->currentData().toInt();
		bool was = loading_;
		loading_ = true;
		value_->tier = c == ALT_VC_TIER;
		if (c == ALT_VC_RANDOM) {
			value_->setRange(1, 100);
			value_->setSuffix(" %");
		} else if (c == ALT_VC_TIER) {
			value_->setRange(1, ALT_TIER_PRIME);
			value_->setSuffix("");
		} else {
			value_->setRange(c == ALT_VC_MONTHS ? 1 : 0, 100000000);
			value_->setSuffix("");
		}
		loading_ = was;
		rename_designs();
	}

	/* guarda el formulario en cfg_ (sin escribir aun en el nucleo) */
	void store_editor()
	{
		if (cur_ < 0)
			return;
		alt_look &l = *edited();
		copy_to(l.tpl, sizeof(l.tpl), tpl_->currentData().toString());
		copy_to(l.character, sizeof(l.character), char_->currentData().toString());
		copy_to(l.title, sizeof(l.title), title_->text());
		copy_to(l.text, sizeof(l.text), text_->text());
		copy_to(l.image, sizeof(l.image), image_->text());
		copy_to(l.sound, sizeof(l.sound), sound_->text());
		l.volume = volume_->value();
		l.duration_ms = (int)(dur_->value() * 1000.0);
		if (sel_ < 0) {
			cfg_.min_amount = min_->value();
		} else {
			cfg_.var[sel_].cond = cond_->currentData().toInt();
			cfg_.var[sel_].value = value_->value();
		}
	}

	void add_variation()
	{
		if (cur_ < 0)
			return;
		store_editor();
		int slot = -1;
		for (int i = 0; i < ALT_MAX_VARIATIONS; i++)
			if (!cfg_.var[i].used) {
				slot = i;
				break;
			}
		if (slot < 0)
			return;
		const int k = kinds_[cur_];
		alt_variation &v = cfg_.var[slot];
		v.used = true;
		v.look = cfg_.look; /* parte del diseno base */
		if (A->var_cond_supported(k, ALT_VC_MIN_AMOUNT)) {
			v.cond = ALT_VC_MIN_AMOUNT;
			v.value = k == 3 ? 5 : 1000;
		} else if (A->var_cond_supported(k, ALT_VC_MONTHS)) {
			v.cond = ALT_VC_MONTHS;
			v.value = 12;
		} else if (A->var_cond_supported(k, ALT_VC_TIER)) {
			v.cond = ALT_VC_TIER;
			v.value = 3;
		} else {
			v.cond = ALT_VC_RANDOM;
			v.value = 10;
		}
		sel_ = slot;
		fill_designs();
		show_design();
		save_now();
	}

	void remove_variation()
	{
		if (sel_ < 0)
			return;
		cfg_.var[sel_].used = false;
		sel_ = -1;
		fill_designs();
		show_design();
		save_now(false);
	}

	void changed()
	{
		if (loading_)
			return;
		update_preview();
		save_timer_.start();
	}

	/* la vista previa usa datos que cumplen la condicion de la variacion */
	void update_preview()
	{
		qlonglong amount = 500;
		int tier = 1, months = 12;
		if (sel_ >= 0) {
			int c = cond_->currentData().toInt();
			if (c == ALT_VC_MIN_AMOUNT || c == ALT_VC_EXACT)
				amount = value_->value();
			else if (c == ALT_VC_TIER)
				tier = value_->value();
			else if (c == ALT_VC_MONTHS)
				months = value_->value();
		}
		/* detalle de ejemplo que cuadra con el evento */
		QString det;
		int k = cur_ >= 0 ? kinds_[cur_] : -1;
		if (k == ALT_SUPERCHAT || k == ALT_SUPERSTICKER)
			det = QString("5,00 ") + QChar(0x20AC);
		else if (k == ALT_GIFT)
			det = p_ == 3 ? QString("Rosa x5") : QString("Joyas");
		else if (k == ALT_KICKS)
			det = "Hype";
		else if (k == ALT_MEMBER)
			det = T("Prueba.Nivel");
		else if (k == ALT_STREAM_ON)
			det = T("Prueba.Titulo");
		preview_->set(sample(title_->text(), amount, tier, months, det),
			      sample(text_->text(), amount, tier, months, det), image_->text());
	}

	void save_now(bool from_editor = true)
	{
		save_timer_.stop();
		if (cur_ < 0 || loading_)
			return;
		if (from_editor)
			store_editor();
		A->set_cfg(p_, kinds_[cur_], &cfg_);
	}

	/* Usar tal cual: plantilla y personaje en todas las alertas de todas las
	 * plataformas (sin tocar textos, sonidos ni archivos propios).
	 * Usar como base: solo en el diseno que se esta editando. */
	void open_prefab()
	{
		if (cur_ < 0)
			return;
		store_editor();
		PrefabDialog d(this, u8(edited()->tpl), u8(edited()->character));
		if (d.exec() != QDialog::Accepted)
			return;
		QByteArray t = d.tpl.toUtf8(), c = d.chr.toUtf8();
		auto put = [&](alt_look &l) {
			std::snprintf(l.tpl, sizeof(l.tpl), "%s", t.constData());
			std::snprintf(l.character, sizeof(l.character), "%s", c.constData());
		};
		if (d.all) {
			save_now();
			for (int p = 0; p < 4; p++)
				for (int k = 0; k < 64; k++) {
					if (!A->kind_supported(p, k))
						continue;
					alt_alert_cfg x;
					A->get_cfg(p, k, &x);
					put(x.look);
					for (int v = 0; v < ALT_MAX_VARIATIONS; v++)
						if (x.var[v].used)
							put(x.var[v].look);
					A->set_cfg(p, k, &x);
				}
			A->get_cfg(p_, kinds_[cur_], &cfg_);
		} else {
			put(*edited());
			A->set_cfg(p_, kinds_[cur_], &cfg_);
		}
		show_design();
	}

	void copy_menu(QWidget *anchor)
	{
		if (cur_ < 0)
			return;
		save_now();
		QMenu m(this);
		m.addAction(T("Panel.CopiarATodos"), this, [this] {
			for (int i = 0; i < kinds_.size(); i++)
				copy_look(i);
		});
		m.addSeparator();
		for (int i = 0; i < kinds_.size(); i++)
			if (i != cur_)
				m.addAction(labels_[i], this, [this, i] { copy_look(i); });
		m.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
	}

	/* Copia el aspecto (plantilla, imagen, sonido, volumen, duracion; no los
	 * textos, que son de cada evento) y las variaciones que el otro evento
	 * admita, con sus disenos. */
	void copy_look(int i)
	{
		if (i == cur_)
			return;
		alt_alert_cfg dst;
		A->get_cfg(p_, kinds_[i], &dst);
		auto take = [](alt_look &d, const alt_look &s) {
			std::memcpy(d.tpl, s.tpl, sizeof(d.tpl));
			std::memcpy(d.character, s.character, sizeof(d.character));
			std::memcpy(d.image, s.image, sizeof(d.image));
			std::memcpy(d.sound, s.sound, sizeof(d.sound));
			d.volume = s.volume;
			d.duration_ms = s.duration_ms;
		};
		take(dst.look, cfg_.look);
		for (int v = 0; v < ALT_MAX_VARIATIONS; v++) {
			const alt_variation &sv = cfg_.var[v];
			alt_variation &dv = dst.var[v];
			if (!sv.used || !A->var_cond_supported(kinds_[i], sv.cond)) {
				dv.used = false;
				continue;
			}
			alt_look keep = dv.used ? dv.look : dst.look;
			dv = sv;
			dv.look = keep;
			take(dv.look, sv.look);
		}
		A->set_cfg(p_, kinds_[i], &dst);
	}

	int p_;
	int cur_ = -1;
	int sel_ = -1; /* -1 = diseno base; 0..N-1 = hueco de la variacion */
	bool loading_ = false;
	alt_alert_cfg cfg_{};
	QVector<int> kinds_;
	QStringList labels_;
	QLabel *status_;
	QLineEdit *chan_ = nullptr, *key_ = nullptr;
	QComboBox *acct_ = nullptr;
	int acc_ = 0;
	QPushButton *login_, *logout_;
	QListWidget *list_ = nullptr;
	QComboBox *design_ = nullptr, *cond_ = nullptr;
	QPushButton *vdel_ = nullptr;
	QWidget *cond_box_ = nullptr;
	QLabel *cond_label_ = nullptr, *min_label_ = nullptr;
	ValueSpin *value_ = nullptr;
	QComboBox *tpl_ = nullptr, *char_ = nullptr;
	QLineEdit *title_ = nullptr, *text_ = nullptr, *image_ = nullptr, *sound_ = nullptr;
	QSlider *volume_ = nullptr;
	QDoubleSpinBox *dur_ = nullptr;
	QSpinBox *min_ = nullptr;
	Preview *preview_ = nullptr;
	QTimer save_timer_;
};

/* ---------- ventana ---------- */

class Panel : public QDialog {
public:
	explicit Panel(QWidget *parent) : QDialog(parent)
	{
		setWindowTitle(T("Panel.TituloVentana"));
		setStyleSheet(kSheet);
		resize(1180, 720);
		auto *v = new QVBoxLayout(this);

		banner_ = new QFrame(this);
		banner_->setObjectName("banner");
		auto *bh = new QHBoxLayout(banner_);
		auto *bl = new QLabel(T("Panel.SinFuente"), banner_);
		bl->setWordWrap(true);
		auto *badd = new QPushButton(T("Panel.AnadirFuente"), banner_);
		badd->setObjectName("primary");
		bh->addWidget(bl, 1);
		bh->addWidget(badd);
		v->addWidget(banner_);
		connect(badd, &QPushButton::clicked, this, [this] {
			A->add_source_to_current_scene();
			tick();
		});

		char scene[256] = "";
		if (A->auto_source(scene, sizeof(scene))) {
			auto *ok = new QLabel(T("Panel.FuenteCreada").arg(u8(scene)), this);
			ok->setObjectName("ok");
			ok->setWordWrap(true);
			v->addWidget(ok);
		}

		tabs_ = new QTabWidget(this);
		v->addWidget(tabs_, 1);

		/* General */
		auto *gen = new QWidget(tabs_);
		auto *gv = new QVBoxLayout(gen);
		auto *gl = new QLabel(T("Panel.GeneralAyuda"), gen);
		gl->setWordWrap(true);
		gv->addWidget(gl);
		auto *row = new QHBoxLayout();
		pause_ = new QPushButton(T("Panel.Pausar"), gen);
		pause_->setCheckable(true);
		auto *skip = new QPushButton(T("Panel.Saltar"), gen);
		auto *add = new QPushButton(T("Panel.AnadirFuente"), gen);
		add->setObjectName("primary");
		row->addWidget(pause_);
		row->addWidget(skip);
		row->addWidget(add);
		row->addStretch(1);
		gv->addLayout(row);
		queue_ = new QLabel(gen);
		queue_->setObjectName("hint");
		gv->addWidget(queue_);
		gv->addStretch(1);
		connect(pause_, &QPushButton::toggled, this, [](bool on) { A->set_paused(on); });
		connect(skip, &QPushButton::clicked, this, [] { A->skip(); });
		connect(add, &QPushButton::clicked, this, [this] {
			A->add_source_to_current_scene();
			tick();
		});
		tabs_->addTab(gen, T("Panel.General"));

		const char *names[] = {"Twitch", "Kick", "YouTube", "TikTok"};
		for (int p = 0; p < 4; p++) {
			auto *t = new PlatformTab(p, tabs_);
			plats_.push_back(t);
			tabs_->addTab(t, names[p]);
		}

		/* Historial */
		auto *hist = new QWidget(tabs_);
		auto *hv = new QVBoxLayout(hist);
		table_ = new QTableWidget(0, 5, hist);
		table_->setHorizontalHeaderLabels(
			{T("Panel.Hora"), T("Panel.Plataforma"), T("Panel.Evento"), T("Panel.Usuario"), T("Panel.Detalle")});
		table_->horizontalHeader()->setStretchLastSection(true);
		table_->verticalHeader()->hide();
		table_->setSelectionBehavior(QAbstractItemView::SelectRows);
		table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
		hv->addWidget(table_, 1);
		auto *hb = new QHBoxLayout();
		auto *rep = new QPushButton(T("Panel.Repetir"), hist);
		rep->setObjectName("primary");
		auto *clr = new QPushButton(T("Panel.BorrarHistorial"), hist);
		clr->setObjectName("danger");
		auto *hh = new QLabel(T("Panel.RepetirAyuda"), hist);
		hh->setObjectName("hint");
		hb->addWidget(rep);
		hb->addWidget(clr);
		hb->addWidget(hh, 1);
		hv->addLayout(hb);
		connect(rep, &QPushButton::clicked, this, [this] {
			if (table_->currentRow() >= 0)
				A->history_replay(table_->currentRow());
		});
		connect(table_, &QTableWidget::cellDoubleClicked, this, [](int r, int) { A->history_replay(r); });
		connect(clr, &QPushButton::clicked, this, [this] {
			A->history_clear();
			hist_sig_.clear();
			tick();
		});
		tabs_->addTab(hist, T("Panel.Historial"));

		auto *foot = new QLabel(T("Panel.Pie"), this);
		foot->setObjectName("hint");
		v->addWidget(foot);

		/* pruebas automaticas: pestana inicial */
		if (qEnvironmentVariableIsSet("ALERTATRON_PESTANA"))
			tabs_->setCurrentIndex(qEnvironmentVariableIntValue("ALERTATRON_PESTANA"));

		timer_.setInterval(1000);
		connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
		timer_.start();
		tick();
	}

	void tick()
	{
		banner_->setVisible(A->source_count() == 0);
		pause_->blockSignals(true);
		pause_->setChecked(A->paused());
		pause_->blockSignals(false);
		queue_->setText(T("Panel.EnCola").arg(A->queued()));
		for (auto *t : plats_)
			t->refresh_status();
		refresh_history();
	}

private:
	void refresh_history()
	{
		int n = A->history_count();
		alt_history_row top{};
		bool have = n > 0 && A->history_row(0, &top);
		QString sig = QString::number(n) + "|" + (have ? u8(top.when) + u8(top.user) + u8(top.summary) : "");
		if (sig == hist_sig_)
			return;
		hist_sig_ = sig;
		int sel = table_->currentRow();
		table_->setRowCount(n);
		const char *names[] = {"Twitch", "Kick", "YouTube", "TikTok"};
		for (int i = 0; i < n; i++) {
			alt_history_row r{};
			if (!A->history_row(i, &r))
				break;
			char lab[128];
			A->kind_label_on(r.platform, r.kind, lab, sizeof(lab));
			table_->setItem(i, 0, new QTableWidgetItem(u8(r.when)));
			QString plat = names[r.platform & 3];
			if (r.channel[0])
				plat += QString::fromUtf8(" · ") + u8(r.channel);
			table_->setItem(i, 1, new QTableWidgetItem(plat));
			table_->setItem(i, 2, new QTableWidgetItem(u8(lab)));
			table_->setItem(i, 3, new QTableWidgetItem(u8(r.user)));
			table_->setItem(i, 4, new QTableWidgetItem(u8(r.summary)));
		}
		if (sel >= 0 && sel < n)
			table_->selectRow(sel);
	}

	QFrame *banner_;
	QTabWidget *tabs_;
	QPushButton *pause_;
	QLabel *queue_;
	QVector<PlatformTab *> plats_;
	QTableWidget *table_;
	QString hist_sig_;
	QTimer timer_;
};

QPointer<Panel> g_panel;

/* ---------- panel compacto acoplable (Paneles › Alertatron) ----------
 * Lo que se usa en directo: cola, pausar, saltar, ultimas alertas con
 * Repetir y boton para abrir el disenador completo. */
class Dock : public QWidget {
public:
	Dock() : QWidget(nullptr)
	{
		setStyleSheet(kSheet + QString("QWidget#dock{background:#0d1117;}"));
		setObjectName("dock");
		setAttribute(Qt::WA_StyledBackground);
		/* solo pruebas/capturas: mostrar el panel acoplable flotando */
		if (qEnvironmentVariableIsSet("ALERTATRON_MOSTRAR_DOCK"))
			QTimer::singleShot(3000, this, [this] {
				if (auto *d = qobject_cast<QDockWidget *>(parentWidget())) {
					d->setFloating(true);
					d->resize(270, 400);
					d->show();
				}
			});
		auto *v = new QVBoxLayout(this);
		v->setContentsMargins(6, 6, 6, 6);
		banner_ = new QPushButton(T("Panel.AnadirFuente"), this);
		banner_->setObjectName("primary");
		banner_->setToolTip(T("Panel.SinFuente"));
		v->addWidget(banner_);
		status_ = new QLabel(this);
		status_->setWordWrap(true);
		status_->setObjectName("hint");
		v->addWidget(status_);
		auto *row = new QHBoxLayout();
		pause_ = new QPushButton(T("Dock.Pausar"), this);
		pause_->setCheckable(true);
		auto *skip = new QPushButton(T("Dock.Saltar"), this);
		row->addWidget(pause_);
		row->addWidget(skip);
		v->addLayout(row);
		queue_ = new QLabel(this);
		queue_->setObjectName("hint");
		v->addWidget(queue_);
		list_ = new QListWidget(this);
		list_->setToolTip(T("Dock.RepetirAyuda"));
		v->addWidget(list_, 1);
		auto *row2 = new QHBoxLayout();
		auto *rep = new QPushButton(T("Panel.Repetir"), this);
		auto *open = new QPushButton(T("Dock.AbrirPanel"), this);
		open->setObjectName("primary");
		row2->addWidget(rep);
		row2->addWidget(open);
		v->addLayout(row2);
		setMinimumWidth(220);

		connect(banner_, &QPushButton::clicked, this, [this] {
			A->add_source_to_current_scene();
			tick();
		});
		connect(pause_, &QPushButton::toggled, this, [](bool on) { A->set_paused(on); });
		connect(skip, &QPushButton::clicked, this, [] { A->skip(); });
		connect(rep, &QPushButton::clicked, this, [this] {
			if (list_->currentRow() >= 0)
				A->history_replay(list_->currentRow());
		});
		connect(list_, &QListWidget::itemDoubleClicked, this,
			[this](QListWidgetItem *it) { A->history_replay(list_->row(it)); });
		connect(open, &QPushButton::clicked, this, [this] { alt_panel_show(ALT_UI_ABI, window(), A); });
		timer_.setInterval(1000);
		connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
		timer_.start();
		tick();
		/* oculto de serie (decision suya): se activa en Paneles › Alertatron */
	}

private:
	void tick()
	{
		banner_->setVisible(A->source_count() == 0);
		char buf[512];
		static const char *names[] = {"Twitch", "Kick", "YouTube", "TikTok"};
		QStringList lines;
		for (int p = 0; p < 4; p++)
			for (int a = 0; a < ALT_MAX_CUENTAS; a++) {
				int s = ALT_UI_SLOT(p, a);
				if ((p > 0 || a > 0) && !A->account_active(s))
					continue;
				A->account_status(s, buf, sizeof(buf));
				char nm[128];
				A->account_name(s, nm, sizeof(nm));
				QString who = names[p];
				if (a > 0 || nm[0])
					who += QString(" (") + (nm[0] ? u8(nm) : T("Panel.Cuenta").arg(a + 1)) + ")";
				lines << who + ": " + u8(buf);
			}
		status_->setText(lines.join("\n"));
		pause_->blockSignals(true);
		pause_->setChecked(A->paused());
		pause_->blockSignals(false);
		queue_->setText(T("Panel.EnCola").arg(A->queued()));
		int n = A->history_count();
		if (n > 50)
			n = 50;
		alt_history_row top{};
		bool have = n > 0 && A->history_row(0, &top);
		QString sig = QString::number(A->history_count()) + "|" + (have ? u8(top.when) + u8(top.user) : "");
		if (sig == sig_)
			return;
		sig_ = sig;
		int sel = list_->currentRow();
		list_->clear();
		for (int i = 0; i < n; i++) {
			alt_history_row r{};
			if (!A->history_row(i, &r))
				break;
			char lab[128];
			A->kind_label_on(r.platform, r.kind, lab, sizeof(lab));
			QString line = u8(r.when).left(5) + "  " + u8(r.user) + " · " + u8(lab);
			if (r.summary[0])
				line += " · " + u8(r.summary);
			list_->addItem(line);
		}
		if (sel >= 0 && sel < list_->count())
			list_->setCurrentRow(sel);
	}

	QPushButton *banner_, *pause_;
	QLabel *status_, *queue_;
	QListWidget *list_;
	QString sig_;
	QTimer timer_;
};

} // namespace

extern "C" void *alt_dock_create(int abi, const struct alt_core_api *api)
{
	if (abi != ALT_UI_ABI || !api || api->abi != ALT_UI_ABI)
		return nullptr;
	A = api;
	return new Dock();
}

extern "C" int alt_panel_show(int abi, void *parent, const struct alt_core_api *api)
{
	if (abi != ALT_UI_ABI || !api || api->abi != ALT_UI_ABI)
		return 0;
	A = api;
	if (!g_panel) {
		/* ventana propia (sin padre): sale en la barra de tareas y se puede
		 * maximizar, minimizar y mover a otra pantalla como cualquier programa */
		(void)parent;
		g_panel = new Panel(nullptr);
		g_panel->setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
					Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
		g_panel->setAttribute(Qt::WA_DeleteOnClose);
		if (auto *mw = static_cast<QWidget *>(parent))
			g_panel->setWindowIcon(mw->windowIcon());
	}
	if (g_panel->isMinimized())
		g_panel->showNormal();
	else
		g_panel->show();
	g_panel->raise();
	g_panel->activateWindow();
	return 1;
}

extern "C" void alt_panel_close(void)
{
	if (g_panel)
		g_panel->close();
}
