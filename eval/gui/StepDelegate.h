// 사이드바 단계 한 칸을 그린다: 번호 원(완료면 ✓), 단계 이름, 한 줄 요약.
//
// [상속 + 가상 함수 재정의] QStyledItemDelegate의 paint()와 sizeHint()를 재정의한다.
// Qt의 목록 위젯은 항목을 그릴 때 이 함수들을 기반 클래스 포인터로 부른다.
#pragma once
#include <QStyledItemDelegate>

class StepDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;  // [생성자 상속]
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};
