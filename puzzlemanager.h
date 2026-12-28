#ifndef PUZZLEMANAGER_H
#define PUZZLEMANAGER_H

#include <QObject>

class QWidget;

class PuzzleManager : public QObject
{
public:
    explicit PuzzleManager(QObject* parent = nullptr);

    bool openPuzzle(int puzzleIndex, QWidget* parent);
    bool isSolved(int index) const;
    int solvedCount() const;
    void reset();

private:
    bool solveFlowFree(QWidget* parent);
    bool solveSudoku(QWidget* parent);
    bool solveWaterSort(QWidget* parent);
    bool solveMaze(QWidget* parent);
    bool solveUnblockMe(QWidget* parent);
    bool solveGradient(QWidget* parent);
    bool solveMemory(QWidget* parent);

    bool m_solved[7]{};
};


#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QSpinBox>
#include <QTimer>
#include <QRandomGenerator>
#include <QPainter>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QSet>
#include <QVector>
#include <QColor>
#include <QFont>
#include <QFrame>
#include <QApplication>
#include <QSizePolicy>
#include <algorithm>
#include <cmath>
#include <functional>

namespace
{

//общие функции

QDialog* makeDialog(QWidget* parent, const QString& title)
{
    QDialog* dialog = new QDialog(parent);
    dialog->setWindowTitle(title);
    dialog->setModal(true);
    dialog->setMinimumSize(620, 560);
    return dialog;
}

QLabel* titleLabel(const QString& text)
{
    QLabel* label = new QLabel(text);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-size:20px;font-weight:bold;");
    return label;
}


class FlowBoard : public QWidget
{
public:
    explicit FlowBoard(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(500, 500);
        setFocusPolicy(Qt::StrongFocus);


        m_solution = {
            {0,0,0,0,0},
            {1,1,1,1,0},
            {1,2,2,2,2},
            {3,3,3,3,2},
            {3,3,3,3,3}
        };

        m_endpoints = {
            {QPoint(0,0), QPoint(1,4)},
            {QPoint(1,3), QPoint(2,0)},
            {QPoint(2,1), QPoint(3,4)},
            {QPoint(3,3), QPoint(4,4)}
        };

        m_paths.resize(4);
        m_locked.fill(false, 4);
        m_grid = QVector<QVector<int>>(5, QVector<int>(5, -1));

        for (int color = 0; color < 4; ++color)
        {
            m_grid[m_endpoints[color][0].y()][m_endpoints[color][0].x()] = color;
            m_grid[m_endpoints[color][1].y()][m_endpoints[color][1].x()] = color;
        }
    }

    bool solved() const { return m_solved; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);

        int size = qMin(width(), height()) - 30;
        int cell = size / 5;
        int ox = (width() - cell * 5) / 2;
        int oy = (height() - cell * 5) / 2;

        p.fillRect(rect(), QColor(30,30,30));

        const QColor colors[4] = {
            QColor(235,70,70),
            QColor(70,140,245),
            QColor(75,205,105),
            QColor(220,170,45)
        };

        p.setPen(QPen(QColor(90,90,90), 2));
        p.setBrush(QColor(245,245,245));
        p.drawRect(ox, oy, cell*5, cell*5);

        for (int r=0; r<5; ++r)
        {
            for (int c=0; c<5; ++c)
            {
                p.setPen(QPen(QColor(180,180,180), 1));
                p.setBrush(QColor(248,248,248));
                p.drawRect(ox+c*cell, oy+r*cell, cell, cell);
            }
        }

        for (int color=0; color<4; ++color)
        {
            if (m_paths[color].size() < 2)
                continue;

            p.setPen(QPen(colors[color], qMax(8, cell/4), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            for (int i=1; i<m_paths[color].size(); ++i)
            {
                QPoint a = m_paths[color][i-1];
                QPoint b = m_paths[color][i];
                p.drawLine(
                    QPoint(ox+a.x()*cell+cell/2, oy+a.y()*cell+cell/2),
                    QPoint(ox+b.x()*cell+cell/2, oy+b.y()*cell+cell/2)
                    );
            }
        }

        for (int color=0; color<4; ++color)
        {
            p.setBrush(colors[color]);
            p.setPen(Qt::NoPen);

            for (const QPoint& pt : m_endpoints[color])
            {
                p.drawEllipse(
                    QPointF(ox+pt.x()*cell+cell/2, oy+pt.y()*cell+cell/2),
                    cell*0.28, cell*0.28
                    );
            }
        }

        if (m_drawing && !m_currentPath.isEmpty())
        {
            p.setPen(QPen(colors[m_currentColor], qMax(8, cell/4), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            for (int i=1; i<m_currentPath.size(); ++i)
            {
                QPoint a=m_currentPath[i-1], b=m_currentPath[i];
                p.drawLine(
                    QPoint(ox+a.x()*cell+cell/2, oy+a.y()*cell+cell/2),
                    QPoint(ox+b.x()*cell+cell/2, oy+b.y()*cell+cell/2)
                    );
            }
        }
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        QPoint cell = cellAt(e->pos());
        if (!valid(cell)) return;

        int color = endpointColor(cell);
        if (color < 0) return;
        if (m_locked[color]) return;

        m_paths[color].clear();
        rebuildGridWithout(color);

        m_currentColor = color;
        m_currentPath.clear();
        m_currentPath << cell;
        m_drawing = true;
        update();
    }

    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (!m_drawing) return;

        QPoint cell = cellAt(e->pos());
        if (!valid(cell)) return;

        QPoint last = m_currentPath.last();
        if (cell == last) return;

        int dist = qAbs(cell.x()-last.x()) + qAbs(cell.y()-last.y());
        if (dist != 1) return;

        int occupant = m_grid[cell.y()][cell.x()];
        if (occupant >= 0 && occupant != m_currentColor)
            return;

        int endpoint = endpointColor(cell);
        if (endpoint >= 0 && endpoint != m_currentColor)
            return;

        if (m_currentPath.contains(cell))
        {
            while (!m_currentPath.isEmpty() && m_currentPath.last()!=cell)
                m_currentPath.removeLast();
            update();
            return;
        }

        m_currentPath << cell;
        m_grid[cell.y()][cell.x()] = m_currentColor;
        update();
    }

    void mouseReleaseEvent(QMouseEvent*) override
    {
        if (!m_drawing) return;

        m_drawing=false;

        QPoint end = m_currentPath.isEmpty() ? QPoint(-1,-1) : m_currentPath.last();
        bool correctEnd = false;
        for (const QPoint& pt : m_endpoints[m_currentColor])
        {
            if (pt == end && end != m_currentPath.first())
            {
                correctEnd=true;
                break;
            }
        }

        if (correctEnd)
        {
            m_paths[m_currentColor] = m_currentPath;
            m_locked[m_currentColor] = true;
            checkSolved();
        }
        else
        {
            m_paths[m_currentColor].clear();
            rebuildGridWithout(m_currentColor);
        }

        m_currentPath.clear();
        update();
    }

private:
    QPoint cellAt(const QPoint& pos) const
    {
        int size=qMin(width(),height())-30;
        int cell=size/5;
        int ox=(width()-cell*5)/2;
        int oy=(height()-cell*5)/2;
        return QPoint((pos.x()-ox)/cell,(pos.y()-oy)/cell);
    }

    bool valid(const QPoint& p) const
    {
        return p.x()>=0 && p.x()<5 && p.y()>=0 && p.y()<5;
    }

    int endpointColor(const QPoint& p) const
    {
        for (int c=0;c<4;++c)
            for (const QPoint& ep:m_endpoints[c])
                if (ep==p) return c;
        return -1;
    }

    void rebuildGridWithout(int color)
    {
        for (int r=0;r<5;++r)
            for (int c=0;c<5;++c)
                if (m_grid[r][c]==color)
                    m_grid[r][c]=-1;

        for (int c=0;c<4;++c)
        {
            for (const QPoint& ep:m_endpoints[c])
                m_grid[ep.y()][ep.x()]=c;
            if (c==color) continue;
            for (const QPoint& pt:m_paths[c])
                m_grid[pt.y()][pt.x()]=c;
        }
    }

    void checkSolved()
    {
        if (!std::all_of(m_locked.begin(),m_locked.end(),[](bool v){return v;}))
            return;

        for (int r=0;r<5;++r)
            for (int c=0;c<5;++c)
                if (m_grid[r][c]<0)
                    return;

        m_solved=true;
    }

    QVector<QVector<int>> m_solution;
    QVector<QVector<QPoint>> m_endpoints;
    QVector<QVector<QPoint>> m_paths;
    QVector<QVector<int>> m_grid;
    QVector<bool> m_locked;
    QVector<QPoint> m_currentPath;
    int m_currentColor=-1;
    bool m_drawing=false;
    bool m_solved=false;
};


class ShapeCutWidget : public QWidget
{
public:
    explicit ShapeCutWidget(int shape, QWidget* parent=nullptr)
        : QWidget(parent), m_shape(shape)
    {
        setMinimumSize(500,500);
        m_cells=QVector<QVector<bool>>(10,QVector<bool>(10,true));
    }

    bool solved() const { return m_solved; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(),QColor(30,30,30));

        int cell=36;
        int ox=(width()-cell*10)/2;
        int oy=(height()-cell*10)/2;

        p.setPen(QPen(QColor(80,80,130),1));
        for(int r=0;r<10;++r)
        {
            for(int c=0;c<10;++c)
            {
                if(m_cells[r][c])
                    p.fillRect(ox+c*cell,oy+r*cell,cell-1,cell-1,QColor(55,120,220));
            }
        }
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        int cell=36;
        int ox=(width()-cell*10)/2;
        int oy=(height()-cell*10)/2;
        int c=(e->pos().x()-ox)/cell;
        int r=(e->pos().y()-oy)/cell;
        if(r<0||r>=10||c<0||c>=10) return;

        m_cells[r][c]=false;
        update();
        check();
    }

private:
    bool target(int r,int c) const
    {
        if(m_shape==0)
        {
            static const char* rows[10]={
                "01100110","11111111","11111111","01111110","00111100",
                "00111100","00011000","00011000","00000000","00000000"
            };
            return rows[r][c]=='1';
        }
        if(m_shape==1)
        {
            return ((r==1||r==2||r==3||r==4||r==5||r==6||r==7) &&
                    (c==1||c==2||c==3||c==4||c==5||c==6||c==7) &&
                    !(r>=3&&r<=5&&c>=3&&c<=5));
        }
        static const char* rows[10]={
            "0000000000","0011001100","0110110110","1100110011",
            "1100110011","0110110110","0011001100","0000000000",
            "0000000000","0000000000"
        };
        return rows[r][c]=='1';
    }

    void check()
    {
        for(int r=0;r<10;++r)
            for(int c=0;c<10;++c)
                if(m_cells[r][c] != target(r,c))
                    return;
        m_solved=true;
    }

    int m_shape;
    QVector<QVector<bool>> m_cells;
    bool m_solved=false;
};
//Лабиринт
class MazeWidget : public QWidget
{
public:
    explicit MazeWidget(QWidget* parent=nullptr)
        : QWidget(parent)
    {
        setMinimumSize(520,520);
        setFocusPolicy(Qt::StrongFocus);
        m_w=15; m_h=15;
        m_cells=QVector<QVector<int>>(m_h,QVector<int>(m_w,1));
        generate();
        m_player=QPoint(1,1);
        m_goal=QPoint(m_w-2,m_h-2);
    }

    bool solved() const { return m_solved; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(),QColor(25,25,25));
        int cell=qMin(width()/m_w,height()/m_h);
        int ox=(width()-cell*m_w)/2, oy=(height()-cell*m_h)/2;
        for(int r=0;r<m_h;++r)
            for(int c=0;c<m_w;++c)
            {
                p.fillRect(ox+c*cell,oy+r*cell,cell,cell,
                           m_cells[r][c]?QColor(45,45,45):QColor(235,235,235));
            }
        p.fillRect(ox+m_goal.x()*cell,oy+m_goal.y()*cell,cell,cell,QColor(220,160,40));
        p.fillRect(ox+m_player.x()*cell+cell/5,oy+m_player.y()*cell+cell/5,cell*3/5,cell*3/5,QColor(60,180,255));
    }

    void keyPressEvent(QKeyEvent* e) override
    {
        QPoint d;
        if(e->key()==Qt::Key_W||e->key()==Qt::Key_Up)d=QPoint(0,-1);
        else if(e->key()==Qt::Key_S||e->key()==Qt::Key_Down)d=QPoint(0,1);
        else if(e->key()==Qt::Key_A||e->key()==Qt::Key_Left)d=QPoint(-1,0);
        else if(e->key()==Qt::Key_D||e->key()==Qt::Key_Right)d=QPoint(1,0);
        else { QWidget::keyPressEvent(e); return; }
        QPoint n=m_player+d;
        if(n.x()>=0&&n.x()<m_w&&n.y()>=0&&n.y()<m_h&&!m_cells[n.y()][n.x()])
            m_player=n;
        if(m_player==m_goal)m_solved=true;
        update();
    }

private:
    void carve(int x,int y)
    {
        static const QPoint dirs[4]={QPoint(2,0),QPoint(-2,0),QPoint(0,2),QPoint(0,-2)};
        QVector<int> order={0,1,2,3};
        for(int i=3;i>0;--i) order.swapItemsAt(i,QRandomGenerator::global()->bounded(i+1));
        for(int idx:order)
        {
            QPoint n=QPoint(x,y)+dirs[idx];
            if(n.x()>0&&n.x()<m_w-1&&n.y()>0&&n.y()<m_h-1&&m_cells[n.y()][n.x()])
            {
                m_cells[y+(n.y()-y)/2][x+(n.x()-x)/2]=0;
                m_cells[n.y()][n.x()]=0;
                carve(n.x(),n.y());
            }
        }
    }

    void generate()
    {
        m_cells[1][1]=0;
        carve(1,1);
        m_cells[m_h-2][m_w-2]=0;
    }

    int m_w,m_h;
    QVector<QVector<int>> m_cells;
    QPoint m_player,m_goal;
    bool m_solved=false;
};


struct Block
{
    int r=0,c=0,len=2;
    bool horizontal=true;
    bool red=false;
};

class UnblockWidget : public QWidget
{
public:
    explicit UnblockWidget(QWidget* parent=nullptr):QWidget(parent)
    {
        setMinimumSize(520,520);
        setMouseTracking(true);
        m_blocks={
            {2,0,2,true,true},
            {0,2,3,false,false},
            {0,4,2,false,false},
            {4,0,2,true,false},
            {5,3,2,true,false},
            {1,0,2,true,false}
        };
    }

    bool solved()const{return m_solved;}

protected:
    void paintEvent(QPaintEvent*)override
    {
        QPainter p(this);
        p.fillRect(rect(),QColor(30,30,30));
        const int cell=65;
        const int ox=(width()-cell*6)/2;
        const int oy=(height()-cell*6)/2;

        p.fillRect(ox,oy,cell*6,cell*6,QColor(235,235,235));
        p.setPen(QPen(QColor(120,120,120),1));
        for(int i=0;i<=6;++i)
        {
            p.drawLine(ox+i*cell,oy,ox+i*cell,oy+cell*6);
            p.drawLine(ox,oy+i*cell,ox+cell*6,oy+i*cell);
        }

        p.fillRect(ox+cell*6-8,oy+cell*2,8,cell*2,QColor(225,185,55));

        for(int i=0;i<m_blocks.size();++i)
        {
            const Block& b=m_blocks[i];
            QRectF rect;
            if(b.horizontal)
                rect=QRectF(ox+b.c*cell+3,oy+b.r*cell+8,cell*b.len-6,cell-16);
            else
                rect=QRectF(ox+b.c*cell+8,oy+b.r*cell+3,cell-16,cell*b.len-6);

            p.fillRect(rect,b.red?QColor(220,70,70):QColor(70,130,210));
            p.setPen(QPen(Qt::black,2));
            p.drawRect(rect);
        }
    }

    void mousePressEvent(QMouseEvent*e)override
    {
        const int cell=65;
        const int ox=(width()-cell*6)/2;
        const int oy=(height()-cell*6)/2;

        m_drag=-1;
        for(int i=m_blocks.size()-1;i>=0;--i)
        {
            const Block& b=m_blocks[i];
            QRectF rect=b.horizontal
                              ? QRectF(ox+b.c*cell,oy+b.r*cell,cell*b.len,cell)
                              : QRectF(ox+b.c*cell,oy+b.r*cell,cell,cell*b.len);
            if(rect.contains(e->pos()))
            {
                m_drag=i;
                m_original=m_blocks[i];
                m_press=e->pos();
                break;
            }
        }
    }

    void mouseMoveEvent(QMouseEvent*e)override
    {
        if(m_drag<0)return;

        const int cell=65;
        Block candidate=m_original;
        QPoint delta=e->pos()-m_press;

        if(candidate.horizontal)
            candidate.c=qBound(0,m_original.c+qRound(delta.x()/(double)cell),6-m_original.len);
        else
            candidate.r=qBound(0,m_original.r+qRound(delta.y()/(double)cell),6-m_original.len);

        if(candidate.c==m_blocks[m_drag].c && candidate.r==m_blocks[m_drag].r)
            return;

        bool collision=false;
        for(int i=0;i<m_blocks.size();++i)
        {
            if(i==m_drag)continue;
            if(intersects(candidate,m_blocks[i])){collision=true;break;}
        }

        if(!collision)
        {
            m_blocks[m_drag]=candidate;
            update();
        }
    }

    void mouseReleaseEvent(QMouseEvent*)override
    {
        if(m_drag<0)return;
        m_drag=-1;

        const Block& red=m_blocks[0];
        if(red.c+red.len==6)
            m_solved=true;

        update();
    }

private:
    bool intersects(const Block&a,const Block&b)const
    {
        for(int ar=a.r;ar<a.r+(a.horizontal?1:a.len);++ar)
            for(int ac=a.c;ac<a.c+(a.horizontal?a.len:1);++ac)
                for(int br=b.r;br<b.r+(b.horizontal?1:b.len);++br)
                    for(int bc=b.c;bc<b.c+(b.horizontal?b.len:1);++bc)
                        if(ar==br&&ac==bc)return true;
        return false;
    }

    QVector<Block> m_blocks;
    Block m_original;
    QPoint m_press;
    int m_drag=-1;
    bool m_solved=false;
};

//Градиенты

class GradientWidget : public QWidget
{
public:
    explicit GradientWidget(QWidget* parent=nullptr):QWidget(parent)
    {
        setMinimumSize(520,520);
        setFocusPolicy(Qt::StrongFocus);
        const int n=4;
        m_target.resize(n*n);
        for(int r=0;r<n;++r) for(int c=0;c<n;++c) {
                qreal t=(r*n+c)/15.0;
                m_target[r*n+c]=QColor::fromHsvF(0.58-0.48*t,0.85,0.95);
            }
        m_cells=m_target;
        for(int i=0;i<35;++i) {
            int a=QRandomGenerator::global()->bounded(16);
            int b=QRandomGenerator::global()->bounded(16);
            if(a!=b) std::swap(m_cells[a],m_cells[b]);
        }
    }
    bool solved()const{return m_solved;}
protected:
    void paintEvent(QPaintEvent*)override {
        QPainter p(this);
        const int cell=100,ox=(width()-400)/2,oy=(height()-400)/2;
        for(int i=0;i<16;++i) {
            int r=i/4,c=i%4; QRect rect(ox+c*cell,oy+r*cell,cell-2,cell-2);
            p.fillRect(rect,m_cells[i]);
            p.setPen(i==m_selected ? QPen(Qt::white,4) : QPen(Qt::black,1));
            p.drawRect(rect);
            if(i==m_selected) { p.setPen(Qt::white); p.drawText(rect,Qt::AlignCenter,QString::number(i+1)); }
        }
    }
    void mousePressEvent(QMouseEvent*e)override {
        const int cell=100,ox=(width()-400)/2,oy=(height()-400)/2;
        int c=(e->pos().x()-ox)/cell,r=(e->pos().y()-oy)/cell;
        if(r<0||r>=4||c<0||c>=4) return;
        m_selected=r*4+c; setFocus(); update();
    }
    void keyPressEvent(QKeyEvent* e) override {
        if(m_selected<0) { QWidget::keyPressEvent(e); return; }
        int row=m_selected/4,col=m_selected%4,other=-1;
        if(e->key()==Qt::Key_W||e->key()==Qt::Key_Up) { if(row>0) other=m_selected-4; }
        else if(e->key()==Qt::Key_S||e->key()==Qt::Key_Down) { if(row<3) other=m_selected+4; }
        else if(e->key()==Qt::Key_A||e->key()==Qt::Key_Left) { if(col>0) other=m_selected-1; }
        else if(e->key()==Qt::Key_D||e->key()==Qt::Key_Right) { if(col<3) other=m_selected+1; }
        else { QWidget::keyPressEvent(e); return; }
        if(other>=0) { std::swap(m_cells[m_selected],m_cells[other]); m_selected=other; checkSolved(); update(); }
        e->accept();
    }
private:
    void checkSolved() { m_solved=true; for(int i=0;i<16;++i) if(m_cells[i]!=m_target[i]) {m_solved=false;break;} }
    QVector<QColor> m_target,m_cells;
    int m_selected=-1;
    bool m_solved=false;
};

//Игра на память

class MemoryDialog : public QDialog
{
public:
    explicit MemoryDialog(QWidget* parent=nullptr):QDialog(parent)
    {
        setWindowTitle("Запоминание — 3 раунда");
        setModal(true);
        setMinimumSize(500,500);

        QVBoxLayout* root=new QVBoxLayout(this);
        m_label=new QLabel("Раунд 1");
        m_label->setAlignment(Qt::AlignCenter);
        m_label->setStyleSheet("font-size:20px;font-weight:bold;");
        root->addWidget(m_label);

        QGridLayout* grid=new QGridLayout;
        for(int i=0;i<9;++i)
        {
            QPushButton* b=new QPushButton;
            b->setFixedSize(90,90);
            b->setStyleSheet("background:#555;border:2px solid #222;");
            const int idx=i;
            connect(b,&QPushButton::clicked,this,[this,idx](){clicked(idx);});
            m_buttons.append(b);
            grid->addWidget(b,i/3,i%3);
        }
        root->addLayout(grid);
        m_status=new QLabel("Смотри последовательность...");
        m_status->setAlignment(Qt::AlignCenter);
        root->addWidget(m_status);

        QTimer::singleShot(600,[this](){startRound();});
    }
    bool solved()const{return m_won;}
private:
    void startRound()
    {
        ++m_round;
        m_sequence.clear();
        m_user.clear();
        int len=m_round==1?3:(m_round==2?5:8);
        for(int i=0;i<len;++i)m_sequence.append(QRandomGenerator::global()->bounded(9));
        m_showing=true;
        m_status->setText("Запоминай...");
        m_label->setText(QString("Раунд %1 / 3").arg(m_round));
        showIndex(0);
    }
    void replayRound()
    {
        m_user.clear();
        m_showing=true;
        m_status->setText("Запоминай последовательность...");
        showIndex(0);
    }
    void showIndex(int i)
    {
        if(i>=m_sequence.size())
        {
            m_showing=false;
            m_status->setText("Теперь повтори последовательность");
            return;
        }
        for(QPushButton* b:m_buttons)b->setStyleSheet("background:#555;border:2px solid #222;");
        int idx=m_sequence[i];
        m_buttons[idx]->setStyleSheet("background:#eeeeee;border:3px solid #fff;");
        QTimer::singleShot(420,[this,i](){
            for(QPushButton* b:m_buttons)b->setStyleSheet("background:#555;border:2px solid #222;");
            QTimer::singleShot(180,[this,i](){showIndex(i+1);});
        });
    }
    void clicked(int idx)
    {
        if(m_showing||m_won)return;
        int pos=m_user.size();
        if(pos>=m_sequence.size())return;
        if(idx!=m_sequence[pos])
        {
            m_status->setText("Ошибка. Повтори этот же раунд.");
            m_user.clear();
            QTimer::singleShot(700,[this](){ replayRound(); });
            return;
        }
        m_user.append(idx);
        if(m_user.size()==m_sequence.size())
        {
            if(m_round>=3)
            {
                m_won=true;
                m_status->setText("Победа!");
                QTimer::singleShot(600,this,&QDialog::accept);
            }
            else
            {
                m_status->setText("Раунд пройден!");
                QTimer::singleShot(650,[this](){startRound();});
            }
        }
    }
    QLabel* m_label=nullptr;
    QLabel* m_status=nullptr;
    QVector<QPushButton*> m_buttons;
    QVector<int> m_sequence;
    QVector<int> m_user;
    int m_round=0;
    bool m_showing=false;
    bool m_won=false;
};

//Судоку

bool sudokuValid(const QVector<QVector<int>>& g)
{
    for(int r=0;r<9;++r)
    {
        bool seen[10]={};
        for(int c=0;c<9;++c){int v=g[r][c];if(v<1||v>9||seen[v])return false;seen[v]=true;}
    }
    for(int c=0;c<9;++c)
    {
        bool seen[10]={};
        for(int r=0;r<9;++r){int v=g[r][c];if(v<1||v>9||seen[v])return false;seen[v]=true;}
    }
    for(int br=0;br<9;br+=3)for(int bc=0;bc<9;bc+=3)
        {
            bool seen[10]={};
            for(int r=br;r<br+3;++r)for(int c=bc;c<bc+3;++c){int v=g[r][c];if(v<1||v>9||seen[v])return false;seen[v]=true;}
        }
    return true;
}

//Сортировка цветов

class WaterDialog : public QDialog
{
public:
    explicit WaterDialog(QWidget* parent=nullptr):QDialog(parent)
    {
        setWindowTitle("Water Sort");
        setModal(true);
        setMinimumSize(620,500);
        QVBoxLayout* root=new QVBoxLayout(this);
        root->addWidget(titleLabel("Water Sort"));
        m_status=new QLabel("Выбери пробирку-источник, затем пробирку-цель.");
        m_status->setAlignment(Qt::AlignCenter);
        root->addWidget(m_status);
        QHBoxLayout* row=new QHBoxLayout;
        m_tubes={ {0,1,2,0},{1,2,0,1},{2,0,1,2},{} };
        for(int i=0;i<4;++i)
        {
            QPushButton* b=new QPushButton;
            b->setFixedSize(110,260);
            b->setProperty("tube",i);
            connect(b,&QPushButton::clicked,this,[this,i](){tubeClicked(i);});
            m_buttons.append(b);row->addWidget(b);
        }
        root->addLayout(row);
        updateButtons();
    }
    bool won()const{return m_won;}
private:
    void tubeClicked(int i)
    {
        if(m_selected<0){m_selected=i;m_status->setText("Теперь выбери пробирку, куда переливать.");return;}
        if(i==m_selected){m_selected=-1;return;}
        pour(m_selected,i);m_selected=-1;updateButtons();
        if(isWin()){m_won=true;accept();}
    }
    void pour(int a,int b)
    {
        if(m_tubes[a].isEmpty()||m_tubes[b].size()>=4)return;
        int color=m_tubes[a].last();
        if(!m_tubes[b].isEmpty()&&m_tubes[b].last()!=color)return;
        int n=1;while(n<m_tubes[a].size()&&m_tubes[a][m_tubes[a].size()-1-n]==color)++n;
        n=qMin(n,4-m_tubes[b].size());
        while(n--)m_tubes[b].append(m_tubes[a].takeLast());
    }
    bool isWin()const
    {
        for(const auto&t:m_tubes)
            if(!t.isEmpty())
            {
                QSet<int> colors;
                for(int v:t) colors.insert(v);
                if(t.size()!=4 || colors.size()!=1) return false;
            }
        return true;
    }
    void updateButtons()
    {
        const QString cols[3]={"#e85b5b","#55a9e8","#e3c44e"};
        for(int i=0;i<4;++i)
        {
            QString s="QPushButton{background:#eeeeee;border:3px solid #555;border-radius:18px;font-size:28px;}";
            m_buttons[i]->setStyleSheet(s);
            QString txt;
            const QString symbols[3]={QString::fromUtf8("🔴"),QString::fromUtf8("🔵"),QString::fromUtf8("🟡")};
            for(int j=m_tubes[i].size()-1;j>=0;--j)
            {
                txt += symbols[m_tubes[i][j]];
                if(j>0) txt += "\n";
            }
            m_buttons[i]->setText(txt);
            m_buttons[i]->setToolTip(QString("Слоёв: %1").arg(m_tubes[i].size()));
        }
    }
    QVector<QVector<int>> m_tubes;
    QVector<QPushButton*> m_buttons;
    int m_selected=-1;
    QLabel* m_status=nullptr;
    bool m_won=false;
};

}

//Puzzle manager

PuzzleManager::PuzzleManager(QObject* parent):QObject(parent)
{
    reset();
}

void PuzzleManager::reset()
{
    for(bool& v:m_solved)v=false;
}

bool PuzzleManager::isSolved(int index)const
{
    return index>=0&&index<7&&m_solved[index];
}

int PuzzleManager::solvedCount()const
{
    int n=0;for(bool v:m_solved)if(v)++n;return n;
}

bool PuzzleManager::openPuzzle(int puzzleIndex,QWidget* parent)
{
    if(puzzleIndex<0||puzzleIndex>=7||m_solved[puzzleIndex])return false;
    bool ok=false;
    switch(puzzleIndex)
    {
    case 0:ok=solveFlowFree(parent);break;
    case 1:ok=solveSudoku(parent);break;
    case 2:ok=solveWaterSort(parent);break;
    case 3:ok=solveMaze(parent);break;
    case 4:ok=solveUnblockMe(parent);break;
    case 5:ok=solveGradient(parent);break;
    case 6:ok=solveMemory(parent);break;
    }
    if(ok)m_solved[puzzleIndex]=true;
    return ok;
}

bool PuzzleManager::solveFlowFree(QWidget* parent)
{
    QDialog d(parent);d.setWindowTitle("Flow Free");d.setModal(true);d.setMinimumSize(600,650);
    QVBoxLayout l(&d);l.addWidget(titleLabel("Flow Free — соедини 8 точек"));
    QLabel info("Соедини одинаковые цвета. Линии не должны пересекаться, а всё поле должно быть заполнено.");info.setAlignment(Qt::AlignCenter);l.addWidget(&info);
    FlowBoard board;
    board.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    l.addWidget(&board);
    QDialogButtonBox box(QDialogButtonBox::Close);l.addWidget(&box);QObject::connect(&box,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    d.exec();return board.solved();
}

bool PuzzleManager::solveSudoku(QWidget* parent)
{
    static const int puzzle[9][9]={
        {5,3,0,0,7,0,0,0,0},{6,0,0,1,9,5,0,0,0},{0,9,8,0,0,0,0,6,0},
        {8,0,0,0,6,0,0,0,3},{4,0,0,8,0,3,0,0,1},{7,0,0,0,2,0,0,0,6},
        {0,6,0,0,0,0,2,8,0},{0,0,0,4,1,9,0,0,5},{0,0,0,0,8,0,0,7,9}
    };
    static const int solution[9][9]={
        {5,3,4,6,7,8,9,1,2},{6,7,2,1,9,5,3,4,8},{1,9,8,3,4,2,5,6,7},
        {8,5,9,7,6,1,4,2,3},{4,2,6,8,5,3,7,9,1},{7,1,3,9,2,4,8,5,6},
        {9,6,1,5,3,7,2,8,4},{2,8,7,4,1,9,6,3,5},{3,4,5,2,8,6,1,7,9}
    };
    QDialog d(parent);d.setWindowTitle("Sudoku");d.setModal(true);d.setMinimumSize(650,700);
    QVBoxLayout l(&d);l.addWidget(titleLabel("Sudoku"));
    QGridLayout g;QVector<QLineEdit*> cells;
    for(int r=0;r<9;++r)for(int c=0;c<9;++c)
        {
            QLineEdit* e=new QLineEdit; e->setMaxLength(1);e->setAlignment(Qt::AlignCenter);e->setFixedSize(55,45);
            e->setStyleSheet("font-size:22px;");
            if(puzzle[r][c]){e->setText(QString::number(puzzle[r][c]));e->setReadOnly(true);e->setStyleSheet("font-size:22px;font-weight:bold;background:#dddddd;");}
            cells.append(e);g.addWidget(e,r,c);
        }
    l.addLayout(&g);
    QPushButton check("Проверить");l.addWidget(&check);
    bool won=false;
    QObject::connect(&check,&QPushButton::clicked,&d,[&](){
        for(int r=0;r<9;++r)for(int c=0;c<9;++c){QString t=cells[r*9+c]->text();if(t.isEmpty()||t.toInt()!=solution[r][c]){QMessageBox::warning(&d,"Sudoku","Есть ошибки или пустые клетки.");return;}}
        won=true;d.accept();
    });
    d.exec();return won;
}

bool PuzzleManager::solveWaterSort(QWidget* parent)
{
    WaterDialog d(parent);d.exec();return d.won();
}

bool PuzzleManager::solveMaze(QWidget* parent)
{
    QDialog d(parent);d.setWindowTitle("Лабиринт");d.setModal(true);d.setMinimumSize(600,650);
    QVBoxLayout l(&d);l.addWidget(titleLabel("Лабиринт — найди выход"));
    QLabel info("Управление: WASD или стрелки. Дойди до золотой клетки.");info.setAlignment(Qt::AlignCenter);l.addWidget(&info);
    MazeWidget board;l.addWidget(&board);
    QDialogButtonBox box(QDialogButtonBox::Close);l.addWidget(&box);QObject::connect(&box,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    d.exec();return board.solved();
}

bool PuzzleManager::solveUnblockMe(QWidget* parent)
{
    QDialog d(parent);d.setWindowTitle("Unblock Me");d.setModal(true);d.setMinimumSize(600,650);
    QVBoxLayout l(&d);l.addWidget(titleLabel("Unblock Me"));
    QLabel info("Передвинь блоки так, чтобы красный блок вышел через правую сторону.");info.setAlignment(Qt::AlignCenter);l.addWidget(&info);
    UnblockWidget board;l.addWidget(&board);
    QDialogButtonBox box(QDialogButtonBox::Close);l.addWidget(&box);QObject::connect(&box,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    d.exec();return board.solved();
}

bool PuzzleManager::solveGradient(QWidget* parent)
{
    QDialog d(parent);d.setWindowTitle("I Love Hue — Градиенты");d.setModal(true);d.setMinimumSize(600,650);
    QVBoxLayout l(&d);l.addWidget(titleLabel("Градиенты"));
    QLabel info("Собери плавный цветовой переход. Нажми клетку, чтобы поменять её местами с соседней.");info.setAlignment(Qt::AlignCenter);l.addWidget(&info);
    GradientWidget board;l.addWidget(&board);
    QDialogButtonBox box(QDialogButtonBox::Close);l.addWidget(&box);QObject::connect(&box,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    d.exec();return board.solved();
}

bool PuzzleManager::solveMemory(QWidget* parent)
{
    MemoryDialog d(parent);d.exec();return d.solved();
}

#endif