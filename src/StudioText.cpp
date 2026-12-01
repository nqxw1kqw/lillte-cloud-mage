#include "StudioText.h"
#include <cwchar>
#include <fstream>

const wchar_t* StudioText::get(const wchar_t* vietnamese) const
{
    if(!japanese_ || !vietnamese)return vietnamese;
    struct Pair { const wchar_t* vi;const wchar_t* ja; };
    static constexpr Pair words[]={
        {L"Tệp dự án không hợp lệ",L"プロジェクトファイルが正しくありません"},
        {L"Đường dẫn cảnh phải nằm trong dự án",L"シーンのパスはプロジェクト内に指定してください"},
        {L"Không đọc được dự án",L"プロジェクトを読み込めませんでした"},
        {L"Không ghi được tệp dự án",L"プロジェクトファイルに書き込めませんでした"},
        {L"Không lưu được dự án",L"プロジェクトを保存できませんでした"},
        {L"Không tạo được đối tượng hành vi C++",L"C++の動作オブジェクトを作成できませんでした"},
        {L"Hành vi C++ gặp lỗi khi khởi tạo",L"C++の動作の初期化中にエラーが発生しました"},
        {L"Hành vi C++ gặp lỗi khi cập nhật",L"C++の動作の更新中にエラーが発生しました"},
        {L"Tìm kiếm đang mở đường dẫn kết quả · Xóa bộ lọc để thu gọn",L"検索結果への経路は展開中・検索を解除すると折りたためます"},
        {L"Đã mở nhánh · Không đổi cảnh",L"階層を展開・シーンは維持"},
        {L"Đã thu gọn nhánh · Không đổi cảnh",L"階層を折りたたみ・シーンは維持"},
        {L"Kết quả tìm kiếm đang mở · Xóa bộ lọc để thu gọn",L"検索中は展開表示・検索を解除して折りたたむ"},
        {L"Thu gọn nhánh · Phím Trái khi chọn cây",L"階層を折りたたむ・ツリー選択時は左キー"},
        {L"Mở nhánh · Phím Phải khi chọn cây",L"階層を展開・ツリー選択時は右キー"},

        {L"Bấm hàng làm cha · Về gốc để tháo nhóm · Esc: hủy",L"親にする行を選択・ルートへ戻す・Esc: キャンセル"},
        {L"Bộ lọc tối đa 63 ký tự UTF-16, không chứa ký tự điều khiển",L"検索はUTF-16で63文字まで・制御文字は使用不可"},
        {L"Cây đã đổi hoặc mất focus · Đã hủy di chuyển",L"階層が変わったかフォーカスを喪失・移動をキャンセル"},
        {L"Cây đã đổi · Chọn lại vật cần di chuyển",L"階層が変わりました・移動対象を選び直してください"},
        {L"Kéo sang hàng khác để đổi cha",L"別の行へドラッグして親を変更"},
        {L"Lọc trực tiếp · Enter: giữ bộ lọc · Esc: trở về bộ lọc cũ",L"入力中に絞り込み・Enter: 確定・Esc: 以前の検索に戻す"},
        {L"Thả vào một hàng hoặc nút Về gốc",L"行か「ルートへ」にドロップしてください"},
        {L"Thả để đổi cha · Giữ tư thế ngoài world · Esc: hủy",L"ドロップで親を変更・ワールド姿勢を維持・Esc: キャンセル"},
        {L"Vật đã nằm trong nhóm đó",L"すでにその親に属しています"},
        {L"Đã hủy di chuyển trong cây",L"階層の移動をキャンセルしました"},
        {L"Đã lọc cây · X để xóa bộ lọc · Không đổi cảnh",L"階層を絞り込み・Xで検索解除・シーンは維持"},
        {L"Đã xóa bộ lọc cây",L"階層の検索を解除しました"},
        {L"Đối tượng này được giữ cố định trong cây",L"このオブジェクトの階層は固定されています"},
        {L"Cảnh game cần Nhóm làm cha của vật con",L"ゲームシーンの親はグループにしてください"},
        {L"Giữ vật nguồn trong cụm prefab · Tách liên kết trước khi đưa ra ngoài",L"元の物はプレハブ内に維持・外へ出すにはリンク解除"},
        {L"Không giữ được hướng của vật · Giữ nguyên cây",L"向きを維持できません・階層は維持"},
        {L"Không giữ được tỉ lệ ngoài world trong giới hạn cho phép",L"ワールド倍率を保つには許容倍率を超えます"},
        {L"Không giữ được vị trí trong giới hạn tọa độ cục bộ",L"位置を保つにはローカル座標の上限を超えます"},
        {L"Không lồng cụm có liên kết vào một prefab khác",L"リンク済みプレハブを別のプレハブ内へ移動できません"},
        {L"Không thể thả vào chính vật hoặc nhánh con của nó",L"自分自身や自分の子には移動できません"},
        {L"Không xác định được neo gốc của vật",L"元のアンカー位置を取得できません"},
        {L"Không xác định được vị trí hiện tại của vật",L"現在の位置を取得できません"},
        {L"Không xác định được vị trí nhóm đích",L"移動先の位置を取得できません"},
        {L"Liên kết prefab không hợp lệ",L"プレハブのリンクが不正です"},
        {L"Nhóm mới sẽ vượt độ sâu cho phép",L"変更後の階層が深さの上限を超えます"},
        {L"Đã đổi cha · Giữ tư thế ngoài world · Ctrl+Z: hoàn tác",L"親を変更・ワールド姿勢を維持・Ctrl+Z: 戻す"},
        {L"Bấm hàng làm cha · Lên/xuống + Enter · Esc: hủy",L"親の行を選択・上下キーとEnter・Esc: キャンセル"},
        {L"Chọn cha",L"親を選択"},
        {L"Chọn vật rồi bấm hàng cha · Lên/xuống và Enter cũng dùng được",L"対象を選んで親の行をクリック・上下キーとEnterでも操作可能"},
        {L"Enter: giữ bộ lọc · Esc: trở về bộ lọc cũ",L"Enter: 検索確定・Esc: 以前の検索に戻す"},
        {L"Hiện %d / %d đối tượng",L"表示 %d / %d オブジェクト"},
        {L"Không có kết quả",L"該当なし"},
        {L"Thả để đổi cha",L"ドロップで親を変更"},
        {L"Tên, loại Việt/Nhật hoặc số thứ tự · Không phân biệt dấu và hoa/thường",L"名前・越日タイプ・番号で検索・大文字やアクセントは区別なし"},
        {L"Tìm kiếm cây đối tượng",L"オブジェクト階層を検索"},
        {L"Tìm kiếm · Ctrl+F",L"検索・Ctrl+F"},
        {L"Tìm theo tên, loại hoặc số thứ tự · Giữ các nhánh cha",L"名前・タイプ・番号で検索・親の行も表示"},
        {L"Về gốc",L"ルートへ"},
        {L"Xóa bộ lọc cây",L"階層の検索を解除"},
        {L"Đích chưa hợp lệ",L"この移動先は無効です"},
        {L"Đưa về gốc · Giữ tư thế ngoài world",L"ルートへ移動・ワールド姿勢を維持"},

        {L"Vật liệu còn sửa chưa lưu · Ctrl+S trước khi cập nhật",L"未保存のマテリアルがあります・Ctrl+Sで保存してから更新"},
        {L"Cập nhật cụm",L"ツリーを更新"},
        {L"Khôi phục cụm",L"全体を復元"},
        {L"Lưu lên nguồn",L"ソースに保存"},
        {L"Tách liên kết",L"リンクを解除"},
        {L"Liên kết từ kho",L"一覧からリンク"},
        {L"Chưa liên kết prefab",L"プレハブ未リンク"},
        {L"Chỉnh riêng: %d thuộc tính",L"個別変更: %d 項目"},
        {L"Vị trí đặt được giữ · Ctrl+Z: hoàn tác",L"配置位置は維持・Ctrl+Z: 戻す"},
        {L"Chọn prefab trong kho để liên kết nhánh đang chọn",L"一覧から選択ツリーのリンク元を指定"},
        {L"Đã liên kết prefab · Giữ chỉnh sửa riêng",L"プレハブをリンク・個別変更は維持"},
        {L"Nhánh không khớp prefab · Hãy đặt một bản mới",L"ツリーが一致しません・新しく配置してください"},
        {L"Đã cập nhật prefab · Giữ chỉnh sửa riêng",L"プレハブを更新・個別変更は維持"},
        {L"Đã khôi phục cụm từ prefab · Ctrl+Z: hoàn tác",L"プレハブから復元・Ctrl+Z: 戻す"},
        {L"Đã tách liên kết prefab · Giữ nguyên cụm",L"リンクを解除・ツリーは維持"},
        {L"Prefab đã ở bản mới · Giữ chỉnh sửa riêng",L"最新版です・個別変更は維持"},
        {L"Nguồn v1 đã đổi · Khôi phục cụm hoặc lưu nguồn v2",L"v1の元ファイルが変更されています・復元かv2保存が必要"},
        {L"Định danh gốc prefab đã đổi · Hãy khôi phục cụm",L"ルートIDが変わっています・復元してください"},
        {L"Cấu trúc liên kết xung đột · Tách liên kết hoặc sửa cây trước",L"リンク構造が競合・解除するか階層を修正"},
        {L"Nguồn xóa vật có chỉnh riêng · Giữ nguyên cụm",L"元で個別変更のある物が削除されています・ツリーは維持"},
        {L"Nguồn xóa cha của vật chỉnh riêng · Giữ nguyên cụm",L"個別変更の親が削除されています・ツリーは維持"},
        {L"Cha của vật mới không còn trong cụm · Giữ nguyên cảnh",L"新しい物の親がありません・シーンは維持"},
        {L"Cập nhật prefab không hợp lệ · Giữ nguyên cụm",L"更新データが不正です・ツリーは維持"},
        {L"Nguồn prefab đã đổi · Cập nhật trước khi lưu lên nguồn",L"元ファイルが変わっています・更新してから保存"},
        {L"Không lưu được nguồn prefab · Kiểm tra xung đột hoặc quyền ghi",L"ソースを保存できません・競合と書込み権限を確認"},
        {L"Đã lưu lên nguồn · Cập nhật các cụm khác để nhận thay đổi",L"ソースに保存・他のツリーを更新して反映"},
        {L"Đã nhân bản cả cụm prefab · Ctrl+Z: hoàn tác",L"プレハブ全体を複製・Ctrl+Z: 戻す"},
        {L"Prefab",L"プレハブ"},
        {L"Lưu cụm đang chọn",L"選択ツリーを保存"},
        {L"Lưu gốc nhánh và mọi vật con thành prefab mới",L"選択したルートと子を新規プレハブに保存"},
        {L"Bấm prefab để đặt cụm vào tâm góc nhìn",L"プレハブをクリックして視点の中心に配置"},
        {L"Chưa có prefab. Chọn gốc nhánh rồi bấm Lưu cụm đang chọn.",L"プレハブなし。ルートを選び「選択ツリーを保存」。"},
        {L"Chọn gốc nhánh thường để lưu prefab",L"通常オブジェクトのルートを選択してください"},
        {L"Không tạo được prefab · Không ghi đè tệp có sẵn",L"プレハブを新規保存できません・既存ファイルは維持"},
        {L"Nhánh prefab không hợp lệ · Giữ nguyên cảnh",L"プレハブのツリーが不正です・シーンは維持"},
        {L"Prefab thiếu tài nguyên hoặc script chưa đăng ký",L"プレハブのアセットがないかスクリプトが未登録です"},
        {L"Đã lưu prefab · Bấm trong kho để đặt lại cụm",L"プレハブを保存・一覧からツリーを配置できます"},
        {L"Prefab bị thiếu hoặc hỏng · Giữ nguyên cảnh",L"プレハブがないか破損しています・シーンは維持"},
        {L"Không đủ chỗ cho toàn bộ prefab · Giữ nguyên cảnh",L"ツリー全体を配置できる空きがありません・シーンは維持"},
        {L"Vị trí đặt prefab nằm ngoài giới hạn cảnh",L"プレハブの配置位置がシーンの範囲外です"},
        {L"Cảnh game chỉ nhận prefab có cha là nhóm",L"ゲームシーンでは親がグループのプレハブのみ配置可能"},
        {L"Đã đặt prefab · Chỉnh riêng từng cụm · Ctrl+Z: hoàn tác",L"プレハブを配置・ツリーを個別編集・Ctrl+Z: 戻す"},
        {L"Bấm vật liệu để gán",L"マテリアルを選択して適用"},{L"Quét tài nguyên và nạp lại vật liệu, ảnh",L"アセットを再走査・マテリアルと画像を再読込"},
        {L"Lưu thành mới",L"新規保存"},
        {L"Tách riêng",L"個別にする"},
        {L"Riêng trong cảnh",L"シーン内で個別"},
        {L"Dùng chung · %d đối tượng",L"共有・%d 個のオブジェクト"},
        {L"Chỉnh riêng cho đối tượng này",L"このオブジェクトだけを編集"},
        {L"Sửa ở thẻ Vật liệu hoặc Texture.",L"マテリアルかテクスチャで編集。"},
        {L"Mọi vật dùng tệp này đều đổi theo.",L"同じリソースの全オブジェクトに反映。"},
        {L"Tạo tệp để dùng lại trên vật khác.",L"ファイルに保存して再利用できます。"},
        {L"Ctrl+S lưu cả vật liệu dùng chung.",L"Ctrl+Sで共有マテリアルも保存。"},
        {L"Quét lại: nạp tệp · Ctrl+Z: hoàn tác.",L"再読込: ファイルを反映・Ctrl+Z: 戻す"},
        {L"Chưa có vật liệu. Chọn vật → Tài nguyên → Lưu thành mới.",L"マテリアルなし。選択→リソース→新規保存。"},
        {L"Chọn đối tượng có bề mặt để gán vật liệu",L"描画対象を選択してマテリアルを適用してください"},
        {L"Vật liệu phải là tệp .crowmat trong dự án",L"プロジェクト内の.crowmatを選択してください"},
        {L"Không nạp được vật liệu dùng chung · Giữ nguyên cảnh",L"共有マテリアルを読み込めません・シーンは維持"},
        {L"Không tạo được vật liệu mới · Không ghi đè tệp có sẵn",L"新規保存できません・既存ファイルは維持"},
        {L"Đã tạo vật liệu mới · Bấm trong kho để gán cho vật khác",L"新規マテリアルを保存・一覧から他の物に適用"},
        {L"Đã gán vật liệu dùng chung · Ctrl+S: lưu",L"共有マテリアルを適用・Ctrl+S: 保存"},
        {L"Đã tách riêng · Giữ nguyên màu, ảnh và UV",L"個別にしました・色と画像とUVは維持"},
        {L"Vật liệu dùng chung không hợp lệ",L"共有マテリアルが不正です"},
        {L"Các bản dùng chung vật liệu không đồng nhất",L"共有マテリアルの値が一致しません"},
        {L"Thiếu vật liệu dùng chung · Khôi phục tệp hoặc tách riêng",L"共有マテリアルがありません・復元するか個別にしてください"},
        {L"Vật liệu đã đổi ngoài editor · Quét lại để nạp, Ctrl+Z để giữ chỉnh sửa",L"外部で変更されています・再読込で反映、Ctrl+Zで編集内容に戻せます"},
        {L"Không lưu được vật liệu · Kiểm tra tệp và quyền ghi",L"保存できません・ファイルと書込み権限を確認"},
        {L"Đã nạp lại vật liệu · Ctrl+Z: hoàn tác thay đổi",L"マテリアルを再読込・Ctrl+Z: 変更を戻す"},
        {L"Bấm vật liệu trong kho để gán dùng chung",L"一覧から共有マテリアルを選択"},
        {L"Cảnh hoặc vật liệu dùng chung bị thiếu hay không hợp lệ",L"シーンか共有マテリアルがないか不正です"},
        {L"Đường dẫn vật liệu nằm ngoài dự án",L"マテリアルのパスがプロジェクト外です"},
        {L"Đã chỉnh alpha và độ đục · F5 để chơi thử",L"アルファと不透明度を変更・F5でテスト"},
        {L"Chế độ ảnh",L"画像モード"},
        {L"Ngưỡng cắt",L"カットしきい値"},
        {L"Cắt nền",L"カット"},
        {L"Đặc",L"不透明"},
        {L"RGBA · Cắt nền",L"RGBA・カット"},
        {L"RGB · Đặc",L"RGB・不透明"},
        {L"Cắt nền chỉ đổi hình, giữ va chạm.",L"カットは表示のみ・当たり判定は維持。"},
        {L"Gán ảnh để chỉnh UV và cắt nền.",L"画像を適用するとUVとカットを編集可能。"},
        {L"Trong suốt",L"半透明"},
        {L"Độ đục",L"不透明度"},
        {L"Độ đục: 0 ẩn · 1 đặc · Giữ va chạm",L"不透明度: 0で非表示、1で不透明・衝突は維持"},
        {L"Khôi phục gốc ở thẻ Vật liệu.",L"標準に戻す: マテリアルタブ。"},
        {L"Texture",L"テクスチャ"},{L"Model",L"モデル"},{L"Nhập ảnh",L"画像を読み込む"},
        {L"Chọn từ kho",L"アセットから選択"},{L"Gỡ ảnh",L"画像を解除"},{L"Ảnh gốc",L"元の画像"},
        {L"Lặp ngang",L"横の繰り返し"},{L"Lặp dọc",L"縦の繰り返し"},{L"Dời UV X",L"UV横オフセット"},{L"Dời UV Y",L"UV縦オフセット"},
        {L"Màu RGB · UV lặp",L"RGBカラー・UVリピート"},
        {L"Gỡ ảnh giữ màu và shader.",L"解除しても色とシェーダーは維持。"},
        {L"Bấm ảnh để gán cho vật chọn",L"画像を選択対象へ適用"},
        {L"Bấm để gán ảnh cho đối tượng đang chọn",L"選択したオブジェクトに画像を適用"},
        {L"Bấm ảnh trong kho Texture để gán",L"テクスチャ一覧から画像を選択"},
        {L"Chưa có ảnh. Bấm Nhập ảnh để đưa texture vào dự án.",L"画像がありません。「画像を読み込む」で追加してください。"},
        {L"Chọn đối tượng có bề mặt để gán texture",L"テクスチャを適用する描画対象を選択してください"},
        {L"Đã gán texture · F5 để chơi thử",L"テクスチャを適用・F5でテスト"},
        {L"Đã gỡ texture · Giữ màu và shader",L"画像を解除・色とシェーダーは維持"},
        {L"Đã chỉnh UV · F5 để chơi thử",L"UVを変更・F5でテスト"},
        {L"Đã nhập texture vào dự án",L"プロジェクトに画像を読み込みました"},
        {L"Texture không nạp được hoặc lớn hơn 4096 px",L"画像を読み込めないか4096pxを超えています"},
        {L"Có texture không nạp được · Kiểm tra ảnh hoặc gỡ texture trước khi chạy",L"読み込めない画像があります。修正または解除してから実行してください"},
        {L"Vật liệu",L"マテリアル"},{L"Shader",L"シェーダー"},
        {L"Gốc",L"標準"},{L"Không đèn",L"無照明"},{L"Phát sáng",L"発光"},
        {L"Shader mây mềm · F5: chạy thử",L"雲シェーダー・F5: テスト"},
        {L"Shader biển · F5: chạy thử",L"海シェーダー・F5: テスト"},
        {L"Toon nhân vật · F5: chạy thử",L"キャラクタートゥーン・F5: テスト"},
        {L"DxLib cơ bản · F5: chạy thử",L"DxLib標準描画・F5: テスト"},
        {L"Viền sáng ×",L"リム光 ×"},{L"Độ mềm ×",L"光の回り込み ×"},{L"Viền Toon ×",L"トゥーン輪郭 ×"},
        {L"Độ gợn sóng ×",L"波の強さ ×"},{L"Tốc độ sóng ×",L"波の速度 ×"},
        {L"Khôi phục gốc",L"標準に戻す"},{L"Xem trực tiếp",L"即時プレビュー"},
        {L"Gốc: shader có sẵn · F5: chạy thử",L"標準: 組み込み描画・F5: テスト"},
        {L"Đối tượng này không có bề mặt.",L"このオブジェクトに表面はありません。"},
        {L"Đã khôi phục vật liệu gốc",L"標準マテリアルに戻しました"},
        {L"Đã chỉnh vật liệu · F5 để chơi thử",L"マテリアルを変更・F5でテスト"},
        {L"Camera bám nhân vật",L"追従カメラ"},
        {L"Biển · Ngưỡng thua",L"海面・ゲームオーバー境界"},
        {L"Tốc độ chạy ×",L"移動速度 ×"},{L"Lực nhảy ×",L"ジャンプ力 ×"},
        {L"Trọng lực ×",L"重力 ×"},{L"Nhảy đôi ×",L"二段ジャンプ ×"},
        {L"Khoảng cách ×",L"追従距離 ×"},{L"Tâm nhìn cao ×",L"注視点の高さ ×"},
        {L"Độ nhạy chuột ×",L"マウス感度 ×"},{L"Tốc độ bám ×",L"追従速度 ×"},
        {L"Xem góc nhìn game",L"ゲームカメラで確認"},{L"Quay lại chỉnh cảnh",L"シーン編集に戻る"},
        {L"Va chạm theo mái model của mây.",L"雲モデルの上面で衝突を判定。"},
        {L"Vị trí Y là mặt biển và ngưỡng thua.",L"Y座標は海面と失敗判定の高さです。"},
        {L"Controller phù thủy của game DxLib.",L"DxLibゲームの魔法使いコントローラー。"},
        {L"Camera tự bám theo nhân vật.",L"キャラクターを自動追従します。"},
        {L"1,0 × giữ cơ chế hiện tại.",L"1.0 × は現在の動作を維持。"},
        {L"Thành phần gameplay có sẵn của game.",L"ゲーム組み込みのコンポーネント。"},
        {L"F5 chạy với thông số vừa lưu.",L"F5で保存した設定を実行。"},
        {L"Thông số game: mở thẻ Hành vi.",L"動作タブでゲーム設定を編集。"},
        {L"Đã chỉnh thông số game · F5 để chơi thử",L"ゲーム設定を変更・F5でテスト"},
        {L"Thành phần",L"コンポーネント"},
        {L"F4: chỉnh cảnh · F5: lưu cảnh",L"F4: シーン編集 · F5: シーン保存"},
        {L"Gắn collider hộp",L"ボックス衝突を追加"},
        {L"Gỡ collider",L"衝突を削除"},
        {L"Gắn đèn điểm",L"ポイントライトを追加"},
        {L"Gỡ đèn",L"ライトを削除"},
        {L"Gắn hành vi C++",L"C++動作を追加"},
        {L"Gỡ hành vi",L"動作を削除"},
        {L"Gỡ hình 3D",L"3D表示を削除"},
        {L"Gắn hình 3D",L"3D表示を追加"},
        {L"Chọn model trong kho để gắn vào đối tượng",L"アセットから対象に適用するモデルを選択してください"},
        {L"Hướng dẫn C++",L"C++ガイド"},
        {L"Gỡ thành phần giữ đối tượng, biến đổi và vật con · Ctrl+Z: hoàn tác",L"削除後もオブジェクト・変換・子を保持 · Ctrl+Zで元に戻す"},
        {L"Chọn một đối tượng thường để gắn hoặc gỡ thành phần.",L"コンポーネントを編集する通常のオブジェクトを選択してください。"},
        {L"Căn theo model",L"モデルに合わせる"},
        {L"Sửa hộp 3D",L"衝突箱を編集"},
        {L"Kéo sáu mặt hộp, giữ model nguyên vị trí.",L"6面をドラッグ。モデルの位置は変わりません。"},
        {L"Bật collider để sửa hộp 3D.",L"衝突を有効にすると箱を編集できます。"},
        {L"Shift: bám bước cục bộ · Ctrl+Z: hoàn tác",L"Shift: ローカルスナップ · Ctrl+Z: 元に戻す"},
        {L"Kéo mặt hộp · Shift: bám bước · Ctrl+Z: hoàn tác",L"面をドラッグ · Shift: スナップ · Ctrl+Z: 元に戻す"},
        {L"Đã chỉnh mặt collider · Ctrl+Z: hoàn tác",L"衝突箱の面を変更しました · Ctrl+Z: 元に戻す"},
        {L"Đã gắn thành phần · Ctrl+Z: hoàn tác",L"コンポーネントを追加しました · Ctrl+Z: 元に戻す"},
        {L"Đã gỡ thành phần · Đối tượng vẫn được giữ",L"コンポーネントを削除しました · オブジェクトは保持"},
        {L"Mở mã C++",L"C++コードを開く"},
        {L"Tốc độ X",L"速度 X"},
        {L"Tốc độ Y",L"速度 Y"},
        {L"Tốc độ Z",L"速度 Z"},
        {L"Biên độ X",L"振幅 X"},
        {L"Biên độ Y",L"振幅 Y"},
        {L"Biên độ Z",L"振幅 Z"},
        {L"Tốc độ đi",L"移動速度"},
        {L"Trọng lực",L"重力"},
        {L"Lực nhảy",L"ジャンプ速度"},
        {L"Biên độ cỡ",L"拡縮振幅"},
        {L"Không tìm thấy tệp nguồn hoặc hướng dẫn",L"ソースまたはガイドのファイルが見つかりません"},
        {L"Đã mở tệp bằng ứng dụng mặc định",L"既定のアプリでファイルを開きました"},
        {L"Không mở được tệp · Hãy kiểm tra ứng dụng mặc định",L"ファイルを開けません · 既定のアプリを確認してください"},
        {L"Khối hộp",L"キューブ"},
        {L"Camera",L"カメラ"},
        {L"Hành vi",L"動作"},
        {L"Bật hành vi",L"動作を有効化"},
        {L"Lớp C++",L"C++クラス"},
        {L"Tham số X",L"パラメータX"},
        {L"Tham số Y",L"パラメータY"},
        {L"Tham số Z",L"パラメータZ"},
        {L"Nhịp",L"レート"},
        {L"+ Khối hộp",L"+ キューブ"},
        {L"+ Đối tượng rỗng",L"+ 空のオブジェクト"},
        {L"+ Camera",L"+ カメラ"},
        {L"Thế giới 3D · Tọa độ độc lập · Lưới: 1 đơn vị",L"3Dワールド · 独立座標 · グリッド: 1単位"},
        {L"+/− Lớp C++: gắn hoặc gỡ hành vi",L"C++クラスの+/−で動作を追加・削除"},
        {L"Hành vi chỉ chạy khi bấm F5.",L"動作はF5で実行します。"},
        {L"Lớp mới: đăng ký rồi build C++.",L"新しいクラスは登録後にビルドします。"},
        {L"Chọn lớp C++ trước khi bật hành vi",L"先にC++クラスを選択してください"},
        {L"Gắn vào vật chọn",L"選択対象に適用"},
        {L"Bấm model để gắn",L"モデルをクリックして適用"},
        {L"Giữ biến đổi, va chạm, đèn và hành vi khi gắn model",L"モデル適用時も変換・衝突・ライト・動作を保持"},
        {L"Căn hộp theo model",L"モデルに衝突箱を合わせる"},
        {L"Đã căn hộp va chạm theo model",L"衝突箱をモデルに合わせました"},
        {L"Hãy chọn khối hộp hoặc model hợp lệ",L"キューブまたは有効なモデルを選択してください"},
        {L"Không gắn được model vào vật đang chọn",L"選択中の対象にモデルを適用できません"},
        {L"Đã gắn model · Giữ biến đổi và các thành phần",L"モデルを適用しました · 変換と各コンポーネントを保持"},
        {L"Mây · Tầng %02d",L"雲 · 第%02d段"},
        {L"Mây gameplay",L"ゲームプレイの雲"},
        {L"Nhân vật · Điểm sinh",L"プレイヤー · 開始位置"},
        {L"Gameplay: chỉ chỉnh vị trí XYZ.",L"位置XYZを編集できます。"},
        {L"Gameplay: chỉnh vị trí; đổi bậc tại điểm sinh",L"位置を編集できます。開始段はプレイヤーで変更します"},
        {L"Không thể xóa, ẩn hoặc nhân bản đối tượng gameplay",L"ゲーム用オブジェクトは削除・非表示・複製できません"},
        {L"Không đủ chỗ cho các đối tượng gameplay",L"ゲーム用オブジェクトの容量が不足しています"},
        {L"  ·  Chưa lưu",L"  ·  未保存"},
        {L"Đang chơi thử · Cửa sổ riêng",L"テスト実行中 · 別ウィンドウ"},
        {L"Không gian dựng cảnh",L"シーン編集ワークスペース"},
        {L"Mới",L"新規"},
        {L"Mở",L"開く"},
        {L"Lưu",L"保存"},
        {L"Nhập model",L"モデル読込"},
        {L"Chạy  F5",L"再生  F5"},
        {L"Dừng  F8",L"停止  F8"},
        {L"Hoàn tác",L"元に戻す"},
        {L"Làm lại",L"やり直す"},
        {L"Tìm  F",L"注目  F"},
        {L"Cây đối tượng",L"ヒエラルキー"},
        {L"+ Nhóm",L"+ グループ"},
        {L"Khung cảnh",L"シーン"},
        {L"3D · Chuột phải: xoay",L"3D · 右ドラッグ: 回転"},
        {L"Thuộc tính",L"インスペクター"},
        {L"Cảnh đang mở · %d",L"編集中のシーン · %d"},
        {L" (ẩn)",L" (非表示)"},
        {L"Trước",L"前へ"},
        {L"Sau",L"次へ"},
        {L"Bậc đầu: %d",L"開始段: %d"},
        {L"Giờ: %.0f",L"時刻: %.0f"},
        {L"Seed: %d",L"シード: %d"},
        {L"Tài nguyên",L"アセット"},
        {L"Thông báo",L"メッセージ"},
        {L"Hướng dẫn",L"操作ガイド"},
        {L"Model · %d",L"モデル · %d"},
        {L"Quét lại",L"再読込"},
        {L"Trước · PgUp",L"前へ · PgUp"},
        {L"Sau · PgDn",L"次へ · PgDn"},
        {L"Thư mục dự án",L"プロジェクト内"},
        {L"Bấm model để thêm",L"クリックでモデルを追加"},
        {L"Trang %d / %d",L"ページ %d / %d"},
        {L"Chưa có model. Dùng Nhập model để đưa tài nguyên vào dự án.",L"モデルがありません。「モデル読込」から追加してください。"},
        {L"Trạng thái dự án, cảnh và phiên chơi thử",L"プロジェクト、シーン、テスト実行の状態"},
        {L"Dự án",L"プロジェクト"},
        {L"Cảnh",L"シーン"},
        {L"Chơi thử",L"テスト実行"},
        {L"Chưa chạy · F5 để mở game, F8 để dừng",L"停止中 · F5: 再生 / F8: 停止"},
        {L"%s · Đối tượng %02d",L"%s · オブジェクト %02d"},
        {L"Chọn đối tượng để chỉnh",L"オブジェクトを選択してください"},
        {L"Biến đổi",L"変換"},
        {L"Va chạm",L"コライダー"},
        {L"Đèn",L"ライト"},
        {L"Vị trí X",L"位置 X"},
        {L"Vị trí Y",L"位置 Y"},
        {L"Vị trí Z",L"位置 Z"},
        {L"Xoay X",L"回転 X"},
        {L"Xoay Y",L"回転 Y"},
        {L"Xoay Z",L"回転 Z"},
        {L"Tỉ lệ",L"スケール"},
        {L"Neo bậc",L"接続する段"},
        {L"Hiển thị",L"表示"},
        {L"Cha (0: gốc)",L"親 (0: ルート)"},
        {L"Bật va chạm",L"衝突を有効化"},
        {L"Nửa rộng X",L"半幅 X"},
        {L"Nửa cao Y",L"半高 Y"},
        {L"Nửa sâu Z",L"半奥行 Z"},
        {L"Tâm hộp X",L"中心 X"},
        {L"Tâm hộp Y",L"中心 Y"},
        {L"Tâm hộp Z",L"中心 Z"},
        {L"Bật đèn",L"ライトを有効化"},
        {L"Cường độ",L"強度"},
        {L"Bán kính",L"範囲"},
        {L"Đỏ",L"赤"},
        {L"Lục",L"緑"},
        {L"Lam",L"青"},
        {L"Tâm đèn X",L"光源 X"},
        {L"Tâm đèn Y",L"光源 Y"},
        {L"Tâm đèn Z",L"光源 Z"},
        {L"Có",L"はい"},
        {L"Không",L"いいえ"},
        {L"Hộp theo vị trí, xoay và tỉ lệ nhóm.",L"グループの移動・回転・拡縮を継承します。"},
        {L"Bệ đỡ nhân vật; không cộng điểm.",L"足場として使用可能。得点は増えません。"},
        {L"Đang chiếu: %d/%d đèn gần nhất",L"有効な近接ライト: %d/%d"},
        {L"Nhân bản",L"複製"},
        {L"Xóa / Ẩn",L"削除 / 非表示"},
        {L"Thêm đối tượng",L"オブジェクトを追加"},
        {L"+ Cây",L"+ 木"},
        {L"+ Đèn",L"+ ライト"},
        {L"+ Pha lê",L"+ クリスタル"},
        {L"+ Mây",L"+ 雲"},
        {L"Tab: chọn trường · Trái/phải: chỉnh",L"Tab: 項目選択 · ←/→: 値を変更"},
        {L"%d đối tượng · DxLib %s",L"%d オブジェクト · DxLib %s"},
        {L"Chọn",L"選択"},
        {L"Dời XZ",L"移動 XZ"},
        {L"Cuộn: zoom · Giữa: dịch · F: tìm",L"ホイール: ズーム · 中: 移動 · F: 注目"},
        {L"Bấm trái: chọn đối tượng trong cảnh",L"左クリック: シーンのオブジェクトを選択"},
        {L"Dời XZ + kéo trái: di chuyển vật thể",L"移動 XZ + 左ドラッグ: オブジェクト移動"},
        {L"Shift + kéo: bám lưới; Ctrl+Z: hoàn tác",L"Shift + ドラッグ: グリッド / Ctrl+Z: 戻す"},
        {L"Cuộn chuột: phóng gần / thu xa",L"ホイール: ズームイン / ズームアウト"},
        {L"Kéo chuột giữa: dịch khung nhìn",L"中ドラッグ: ビューを平行移動"},
        {L"Kéo chuột phải: xoay góc nhìn",L"右ドラッグ: ビューを回転"},
        {L"WASD: đi ngang / tới / lùi; Q/E: xuống / lên",L"WASD: 前後左右 / Q・E: 下降・上昇"},
        {L"F hoặc bấm đúp: nhìn gần vật đang chọn",L"F / ダブルクリック: 選択対象に注目"},
        {L"Shift + WASD/QE: camera đi nhanh hơn",L"Shift + WASD/QE: カメラを高速移動"},
        {L"Chỉ đối tượng trong cây cảnh chọn được",L"ヒエラルキー内のオブジェクトを選択可能"},
        {L"Ctrl+N · Tạo dự án",L"Ctrl+N · プロジェクトを新規作成"},
        {L"Ctrl+O · Mở dự án",L"Ctrl+O · プロジェクトを開く"},
        {L"Ctrl+S · Lưu dự án và cảnh",L"Ctrl+S · プロジェクトとシーンを保存"},
        {L"Ctrl+I · Nhập model cùng texture",L"Ctrl+I · モデルとテクスチャを読み込む"},
        {L"F5 · Lưu rồi mở game trong cửa sổ riêng",L"F5 · 保存して別ウィンドウで再生"},
        {L"F8 · Dừng phiên chơi thử",L"F8 · テスト実行を停止"},
        {L"Ctrl+Z · Hoàn tác",L"Ctrl+Z · 元に戻す"},
        {L"Ctrl+Y · Làm lại",L"Ctrl+Y · やり直す"},
        {L"F · Đưa camera về vật thể đã chọn",L"F · 選択したオブジェクトに注目"},
        {L"Tạo nhóm đối tượng",L"オブジェクトのグループを作成"},
        {L"Trang đối tượng trước",L"前のオブジェクト一覧"},
        {L"Trang đối tượng sau",L"次のオブジェクト一覧"},
        {L"Đọc lại model trong assets/models",L"assets/models 内のモデルを再読込"},
        {L"Bấm để thêm model này vào cảnh tại bậc bắt đầu",L"クリックで開始段にモデルを追加"},
        {L"Ctrl+D · Nhân bản đối tượng",L"Ctrl+D · オブジェクトを複製"},
        {L"Delete · Xóa vật thể; đảo nền chuyển sang ẩn",L"Delete · 削除 / 基本の島は非表示"},
        {L"Hãy dừng game trước khi đổi dự án",L"プロジェクトを変更する前にゲームを停止してください"},
        {L"Không mở được dự án · Giữ nguyên dự án hiện tại",L"開けませんでした · 現在のプロジェクトを維持します"},
        {L"Cảnh của dự án không hợp lệ hoặc bị thiếu",L"シーンが無効、または見つかりません"},
        {L"Đã mở dự án",L"プロジェクトを開きました"},
        {L"Hãy dừng game trước khi tạo dự án",L"新規作成する前にゲームを停止してください"},
        {L"Tên dự án/cảnh đã tồn tại · Hãy chọn tên mới",L"同名のプロジェクト / シーンが存在します"},
        {L"Không tạo được dự án",L"プロジェクトを作成できませんでした"},
        {L"Đã tạo dự án · Có thể dựng cảnh và bấm Chạy",L"作成しました · シーンを編集して再生できます"},
        {L"Không lưu được đầy đủ dự án · Chưa chạy game",L"保存が完了していません · ゲームは開始しません"},
        {L"Đã lưu dự án và cảnh",L"プロジェクトとシーンを保存しました"},
        {L"Game đang chạy · F8 để dừng",L"ゲーム実行中 · F8 で停止"},
        {L"Có model không nạp được · Hãy sửa tài nguyên trước khi chạy",L"読み込めないモデルがあります · アセットを確認してください"},
        {L"Dự án vừa lưu không vượt qua kiểm tra",L"保存後のプロジェクト検証に失敗しました"},
        {L"Đã lưu cảnh · Đang mở bản game DxLib",L"保存しました · DxLib ゲームを起動しています"},
        {L"Dự án có thay đổi chưa lưu.\n\nCó: lưu rồi tiếp tục.\nKhông: bỏ thay đổi.\nHủy: tiếp tục chỉnh.",L"未保存の変更があります。\n\nはい: 保存して続行\nいいえ: 変更を破棄\nキャンセル: 編集に戻る"},
        {L"Đã nhập model và các texture vào dự án",L"モデルとテクスチャを読み込みました"},
        {L"Chọn vật thể hoặc bấm một model trong kho để thêm",L"オブジェクトを選択 / アセット内のモデルをクリックして追加"},
        {L"Đã đổi ngôn ngữ giao diện",L"表示言語を変更しました"},
        {L"Đã đổi ngôn ngữ · Không lưu được tùy chọn",L"言語を変更しました · 設定を保存できませんでした"},
        {L"Đã thêm model · F: tìm vật thể",L"モデルを追加しました · F: 注目"},
        {L"Chỉ nhân bản đồ trang trí hoặc nhóm",L"装飾またはグループのみ複製できます"},
        {L"Đã nhân bản vật thể",L"オブジェクトを複製しました"},
        {L"Đảo nền",L"基本の島"},
        {L"Cây phép",L"魔法の木"},
        {L"Đèn trang trí",L"装飾ライト"},
        {L"Pha lê",L"クリスタル"},
        {L"Mây trang trí",L"装飾の雲"},
        {L"Nhóm",L"グループ"},
        {L"Vật thể",L"オブジェクト"},
        {L"Model 3D",L"3D モデル"},
        {L"Đã hoàn tác",L"元に戻しました"},
        {L"Đã làm lại",L"やり直しました"},
        {L"Đã đạt giới hạn vật thể",L"オブジェクト数の上限に達しました"},
        {L"Đã thêm · F: đưa vật thể vào giữa cảnh",L"追加しました · F: オブジェクトに注目"},
        {L"Hãy gỡ các vật con khỏi nhóm trước khi xóa",L"削除する前に子オブジェクトをグループから外してください"},
        {L"Đã ẩn đảo nền · Có thể hiện lại ở thuộc tính",L"島を非表示にしました · インスペクターで再表示できます"},
        {L"Đã xóa vật thể",L"オブジェクトを削除しました"},
        {L"Không thể tạo vòng lặp cha/con",L"親子関係を循環させることはできません"},
        {L"Nhóm quá sâu hoặc tỉ lệ kế thừa vượt giới hạn",L"階層の深さ、または継承スケールが上限を超えます"},
        {L"Đã chỉnh · Ctrl+S: lưu cảnh",L"変更しました · Ctrl+S: 保存"},
        {L"Đã chỉnh · F5: lưu cảnh",L"変更しました · F5: 保存"},
        {L"Hãy gắn va chạm/đèn vào vật thể hoặc nhóm riêng",L"コライダー / ライトは別のオブジェクトやグループに追加してください"},
        {L"Đã chỉnh va chạm/đèn · Ctrl+S: lưu · F5: chạy thử",L"コライダー / ライトを変更 · Ctrl+S: 保存 / F5: 再生"},
        {L"Không lưu được cảnh · Bản đã lưu vẫn được giữ",L"保存に失敗しました · 既存のシーンは維持されます"},
        {L"Đã lưu cảnh",L"シーンを保存しました"},
        {L"Đã lưu cảnh · Lần mở game sau sẽ tự nạp",L"保存しました · 次回のゲーム起動時に反映されます"},
        {L"Không lưu được · Kiểm tra quyền ghi thư mục",L"保存に失敗しました · フォルダーの書込権限を確認してください"},
        {L"Chưa có tệp cảnh · Dùng cảnh hiện tại",L"シーンファイルがありません · 現在のシーンを使用します"},
        {L"Tệp cảnh không hợp lệ · Giữ nguyên cảnh hiện tại",L"無効なシーンです · 現在のシーンを維持します"},
        {L"Đã nạp cảnh",L"シーンを読み込みました"},
        {L"Không đọc được cảnh · Giữ nguyên cảnh hiện tại",L"読み込めませんでした · 現在のシーンを維持します"},
        {L"Có sửa chưa lưu · Bấm Nạp/F7 lần nữa để bỏ sửa",L"未保存の変更があります · 再度 F7 で破棄して再読込"},
        {L"Game đang chạy · Hãy dừng trước khi chạy lại",L"実行中です · 停止してから再生してください"},
        {L"Chưa có EXE game · Hãy build solution trước",L"ゲーム EXE がありません · ソリューションをビルドしてください"},
        {L"Không tạo được phiên chạy thử",L"テスト実行を作成できませんでした"},
        {L"Không mở được EXE game",L"ゲーム EXE を起動できませんでした"},
        {L"Không quản lý được tiến trình game",L"ゲームのプロセスを管理できませんでした"},
        {L"Đang mở game DxLib…",L"DxLib ゲームを起動中…"},
        {L"Đang dừng game…",L"ゲームを停止中…"},
        {L"Không gửi được yêu cầu dừng",L"停止要求を送信できませんでした"},
        {L"Game đã đóng · Có thể chỉnh cảnh tiếp",L"ゲームが終了しました · 編集を続けられます"},
        {L"Game đã dừng hoặc gặp lỗi",L"ゲームが停止、またはエラーが発生しました"},
        {L"Game đã nạp đúng dự án · Đang chạy",L"プロジェクトを読み込みました · 実行中"},
        {L"Đã dừng phiên game không phản hồi",L"応答しないゲームを停止しました"},
        {L"Không đọc được định dạng model",L"モデル形式を読み込めませんでした"},
        {L"Không tạo được thư mục nhập tài nguyên",L"インポート先フォルダーを作成できませんでした"},
        {L"Thiếu texture mà model tham chiếu",L"モデルが参照するテクスチャがありません"},
        {L"Texture phải nằm trong thư mục model hoặc thư mục con",L"テクスチャはモデルと同じフォルダーか子フォルダーに配置してください"},
        {L"Không sao chép được texture",L"テクスチャをコピーできませんでした"},
        {L"Không ghi được model MV1",L"MV1 モデルを保存できませんでした"},
        {L"Texture của model vẫn trỏ ra ngoài gói tài nguyên",L"テクスチャがアセットパッケージの外部を参照しています"}
,
        {L"Bầu trời đã sẵn sàng",L"準備が完了しました"},
        {L"Đang tải mô hình…",L"モデルを読み込み中…"},
        {L"Đang dựng các tầng mây…",L"雲を構築中…"},
        {L"Đang chuẩn bị bướm và mặt mây…",L"蝶と雲の表面を準備中…"},
        {L"Đang hoàn thiện ánh sáng và cảnh vật…",L"照明とシーンの仕上げ中…"},
        {L"Không nhập được model",L"モデルをインポートできませんでした"}
        ,{L"Dời XYZ",L"移動 XYZ"}
        ,{L"Kéo mũi tên X/Y/Z: dời theo trục",L"X・Y・Z の矢印をドラッグ: 軸方向に移動"}
        ,{L"Kéo thân vật: dời XZ · Ctrl+Z: hoàn tác",L"本体をドラッグ: XZ 移動 / Ctrl+Z: 元に戻す"}
        ,{L"Kéo trục X · Shift: bám lưới · Ctrl+Z: hoàn tác",L"X 軸を移動 · Shift: グリッド · Ctrl+Z: 戻す"}
        ,{L"Kéo trục Y · Shift: bám lưới · Ctrl+Z: hoàn tác",L"Y 軸を移動 · Shift: グリッド · Ctrl+Z: 戻す"}
        ,{L"Kéo trục Z · Shift: bám lưới · Ctrl+Z: hoàn tác",L"Z 軸を移動 · Shift: グリッド · Ctrl+Z: 戻す"}
        ,{L"Xoay",L"回転"}
        ,{L"Đổi cỡ",L"拡縮"}
        ,{L"Đã xoay · Ctrl+Z: hoàn tác",L"回転しました · Ctrl+Z: 元に戻す"}
        ,{L"Đã đổi cỡ đồng đều · Ctrl+Z: hoàn tác",L"等倍で拡縮しました · Ctrl+Z: 元に戻す"}
        ,{L"Xoay X · Shift: bước 15 độ · Ctrl+Z: hoàn tác",L"X 回転 · Shift: 15 度刻み · Ctrl+Z: 戻す"}
        ,{L"Xoay Y · Shift: bước 15 độ · Ctrl+Z: hoàn tác",L"Y 回転 · Shift: 15 度刻み · Ctrl+Z: 戻す"}
        ,{L"Xoay Z · Shift: bước 15 độ · Ctrl+Z: hoàn tác",L"Z 回転 · Shift: 15 度刻み · Ctrl+Z: 戻す"}
        ,{L"Phóng/thu đồng đều · Shift: bước 0,1 · Ctrl+Z: hoàn tác",L"等倍拡縮 · Shift: 0.1 刻み · Ctrl+Z: 戻す"}
        ,{L"Chọn vật thể · F: tìm · Bấm đúp: tìm",L"対象を選択 · F / ダブルクリック: 注目"}
        ,{L"Dời XYZ: kéo mũi tên X/Y/Z",L"移動 XYZ: X・Y・Z の矢印をドラッグ"}
        ,{L"Xoay: kéo vòng màu X/Y/Z",L"回転: X・Y・Z の色付きリングをドラッグ"}
        ,{L"Đổi cỡ: kéo ô vuông, giữ tỉ lệ model",L"拡縮: 四角をドラッグして等倍で拡縮"}
        ,{L"Shift: bám bước · Ctrl+Z/Y: hoàn tác",L"Shift: スナップ · Ctrl+Z/Y: 元に戻す・やり直す"}
        ,{L"Chỉnh riêng",L"個別変更"}
        ,{L"Xem chỉnh riêng: %d mục",L"個別変更を表示: %d 件"}
        ,{L"Đối tượng",L"オブジェクト"}
        ,{L"Gốc đã nhận",L"受信済みの値"}
        ,{L"Đang dùng",L"現在の値"}
        ,{L"Khôi phục",L"復元"}
        ,{L"Khôi phục mục",L"項目を復元"}
        ,{L"Gốc cảnh",L"シーンルート"}
        ,{L"Không có",L"なし"}
        ,{L"Đã xóa",L"削除済み"}
        ,{L"Mặc định",L"既定"}
        ,{L"Hình 3D / Model",L"3D表示 / モデル"}
        ,{L"Nửa hộp X",L"衝突の半幅 X"}
        ,{L"Nửa hộp Y",L"衝突の半幅 Y"}
        ,{L"Nửa hộp Z",L"衝突の半幅 Z"}
        ,{L"Cường độ đèn",L"ライト強度"}
        ,{L"Phạm vi đèn",L"ライト範囲"}
        ,{L"Đèn · Đỏ",L"ライト・赤"}
        ,{L"Đèn · Lục",L"ライト・緑"}
        ,{L"Đèn · Lam",L"ライト・青"}
        ,{L"Script · Giá trị X",L"スクリプト・値 X"}
        ,{L"Script · Giá trị Y",L"スクリプト・値 Y"}
        ,{L"Script · Giá trị Z",L"スクリプト・値 Z"}
        ,{L"Script · Tốc độ",L"スクリプト・速度"}
        ,{L"Màu · Đỏ",L"色・赤"}
        ,{L"Màu · Lục",L"色・緑"}
        ,{L"Màu · Lam",L"色・青"}
        ,{L"Hệ số hiệu ứng",L"エフェクト倍率"}
        ,{L"Tốc độ hiệu ứng",L"エフェクト速度"}
        ,{L"Bật collider",L"衝突の有効化"}
        ,{L"Bật script",L"スクリプトの有効化"}
        ,{L"Tên đối tượng",L"オブジェクト名"}
        ,{L"Lớp script",L"スクリプトクラス"}
        ,{L"Liên kết vật liệu",L"マテリアル参照"}
        ,{L"Cha của vật",L"親オブジェクト"}
        ,{L"Vật thêm cục bộ",L"ローカルで追加"}
        ,{L"Vật đã xóa",L"削除したオブジェクト"}
        ,{L"Chọn một dòng để đối chiếu · Enter: khôi phục mục",L"行を選んで比較・Enter: 項目を復元"}
        ,{L"Khôi phục giá trị gốc đã nhận · Ctrl+Z: hoàn tác",L"受信済みの値に復元・Ctrl+Z: 元に戻す"}
        ,{L"Cụm này chưa có chỉnh sửa riêng.",L"このインスタンスに個別変更はありません。"}
        ,{L"Chọn một đối tượng trong cụm prefab có liên kết.",L"リンクされたプレハブ内のオブジェクトを選択してください。"}
        ,{L"Gốc đã nhận: lần cập nhật gần nhất · Vị trí đặt gốc được giữ.",L"受信済みの値は最後に更新した時点・ルートの配置位置を維持。"}
        ,{L"Bấm dòng hoặc Lên/Xuống: chọn · Enter: khôi phục · Tab: về thuộc tính",L"行をクリック / ↑↓: 選択・Enter: 復元・Tab: プロパティへ"}
        ,{L"Danh sách đã đổi · Chọn lại mục cần khôi phục",L"一覧が変更されました・復元する項目を選び直してください"}
        ,{L"Thay đổi cây: dùng Khôi phục cụm.",L"階層の追加・削除は「全体を復元」を使用してください。"}
        ,{L"Mục này không còn thay đổi",L"この項目に個別変更はありません"}
        ,{L"Cha gốc đã bị xóa · Khôi phục cụm để nhận lại cây",L"元の親が削除されています・全体を復元してください"}
        ,{L"Không khôi phục được thuộc tính này",L"このプロパティを復元できません"}
        ,{L"Khôi phục mục không hợp lệ · Giữ nguyên cảnh",L"復元後の値が無効です・シーンを維持しました"}
        ,{L"Vật liệu còn sửa chưa lưu · Ctrl+S trước khi khôi phục",L"マテリアルに未保存の変更があります・Ctrl+Sで保存してから復元してください"}
        ,{L"Đã khôi phục một thuộc tính · Ctrl+Z: hoàn tác",L"プロパティを復元しました・Ctrl+Z: 元に戻す"}
        ,{L"Không khôi phục được thuộc tính · Giữ nguyên cảnh",L"プロパティを復元できません・シーンを維持しました"}
        ,{L"Ảnh màu",L"カラーテクスチャ"}
        ,{L"Cây phát sáng",L"光る木"}
        ,{L"Prefab riêng",L"プレハブ編集"}
        ,{L"Đang chỉnh nguồn prefab",L"プレハブソースを編集中"}
        ,{L"Quay lại cảnh",L"シーンへ戻る"}
        ,{L"Lưu prefab",L"プレハブを保存"}
        ,{L"Chỉnh từ kho",L"編集して開く"}
        ,{L"Chỉnh: %s",L"編集: %s"}
        ,{L"Về world, giữ camera và lịch sử hoàn tác",L"カメラと編集履歴を維持してシーンへ戻る"}
        ,{L"Ctrl+S · Chỉ lưu nguồn prefab đang chỉnh",L"Ctrl+S・編集中のプレハブソースを保存"}
        ,{L"Chọn chế độ rồi bấm prefab để chỉnh riêng",L"このモードを選び、プレハブをクリックして編集"}
        ,{L"Bấm prefab để mở cảnh chỉnh riêng",L"クリックしてプレハブ専用シーンを開く"}
        ,{L"Chỉnh nguồn prefab trong cảnh riêng",L"専用シーンでプレハブソースを編集"}
        ,{L"Ctrl+S: lưu nguồn · Quay lại cảnh để tiếp tục",L"Ctrl+S: ソースを保存・シーンへ戻って続ける"}
        ,{L"Về cảnh, bấm Cập nhật cụm để nhận bản mới.",L"シーンへ戻り「ツリーを更新」で変更を反映。"}
        ,{L"Prefab đã hết mã đối tượng",L"プレハブのオブジェクトIDが上限に達しました"}
        ,{L"Không thêm được vật con · Kiểm tra độ sâu và tỉ lệ",L"子を追加できません・階層の深さとスケールを確認してください"}
        ,{L"Không mở được prefab · Kiểm tra nguồn và tài nguyên",L"プレハブを開けません・ソースとアセットを確認してください"}
        ,{L"Đang chỉnh prefab riêng · Ctrl+S: lưu nguồn",L"プレハブを編集中・Ctrl+S: ソースを保存"}
        ,{L"Không mở được prefab · Giữ nguyên cảnh",L"プレハブを開けません・現在のシーンを維持しました"}
        ,{L"Nguồn prefab đã đổi hoặc bị thiếu · Quay lại cảnh rồi mở lại",L"プレハブソースが変更または削除されました・シーンへ戻って開き直してください"}
        ,{L"Prefab phải có một gốc tại vị trí 0 và chứa mọi vật con",L"プレハブには原点のルートが1つ必要です・全ての子を含めてください"}
        ,{L"Prefab lồng nhau chưa được hỗ trợ trong cảnh chỉnh riêng",L"専用シーン内の入れ子プレハブは未対応です"}
        ,{L"Prefab chưa hợp lệ · Kiểm tra cây và tài nguyên",L"プレハブが無効です・階層とアセットを確認してください"}
        ,{L"Không lưu được prefab · Kiểm tra xung đột hoặc quyền ghi",L"プレハブを保存できません・競合や書き込み権限を確認してください"}
        ,{L"Đã lưu prefab · Về cảnh và Cập nhật cụm để nhận bản mới",L"プレハブを保存しました・シーンで「ツリーを更新」して反映してください"}
        ,{L"Không lưu được prefab · Giữ nguyên bản đang chỉnh",L"プレハブを保存できません・編集内容を維持しました"}
        ,{L"Gốc prefab được giữ · Chọn vật con để nhân bản",L"ルートは複製できません・子オブジェクトを選んでください"}
        ,{L"Không thể xóa gốc prefab",L"プレハブのルートは削除できません"}
        ,{L"Vật con phải nằm trong gốc prefab",L"子オブジェクトはプレハブのルート内に配置してください"}
        ,{L"Dùng Lưu prefab để lưu nguồn đang chỉnh",L"「プレハブを保存」でソースを保存してください"}
        ,{L"Quay lại cảnh trước khi nạp scene khác",L"別のシーンを開く前に元のシーンへ戻ってください"}
        ,{L"Dừng game và quay lại cảnh trước khi mở prefab riêng",L"ゲームを停止し、シーンに戻ってからプレハブを開いてください"}
        ,{L"Vật liệu world còn sửa chưa lưu · Ctrl+S trước khi mở prefab",L"シーンのマテリアルが未保存です・Ctrl+Sで保存してからプレハブを開いてください"}
        ,{L"Prefab còn sửa chưa lưu · Lưu hoặc chọn bỏ sửa trước khi về cảnh",L"プレハブの変更が未保存です・保存または破棄してからシーンへ戻ってください"}
        ,{L"Đã về cảnh · Cập nhật cụm để nhận prefab mới",L"シーンに戻りました・ツリーを更新してプレハブの変更を反映してください"}
        ,{L"Đã về cảnh · Kiểm tra vật liệu rồi bấm Quét lại",L"シーンに戻りました・マテリアルを確認し再スキャンしてください"}
        ,{L"Quay lại cảnh trước khi đổi dự án",L"プロジェクトを切り替える前にシーンへ戻ってください"}
        ,{L"Quay lại cảnh để chạy F5 · Ctrl+S lưu prefab",L"F5で実行するにはシーンへ戻ってください・Ctrl+Sでプレハブを保存"}
        ,{L"Rời cảnh chỉnh prefab",L"プレハブ編集を終了"}
        ,{L"Chọn prefab trong kho để mở cảnh chỉnh riêng",L"ライブラリのプレハブを選んで専用シーンを開いてください"}
        ,{L"Prefab có thay đổi chưa lưu.\n\nCó: lưu prefab rồi về cảnh.\nKhông: bỏ phần sửa chưa lưu rồi về cảnh.\nHủy: tiếp tục chỉnh prefab.",L"プレハブに未保存の変更があります。\n\nはい: 保存してシーンへ戻る。\nいいえ: 未保存の変更を破棄して戻る。\nキャンセル: 編集を続ける。"}
        ,{L"Trường này không nhận số hoặc đang bị khóa",L"数値入力に対応していないか、ロックされています"}
        ,{L"Hãy nhập một số hữu hạn hợp lệ",L"有効な有限の数値を入力してください"}
        ,{L"Giá trị nằm ngoài giới hạn cho phép",L"入力値が許容範囲外です"}
        ,{L"Neo bậc và số thứ tự cha phải là số nguyên",L"段番号と親番号は整数で入力してください"}
        ,{L"Cha không hợp lệ · Chọn nhóm hoặc gốc cảnh",L"親が無効です・グループまたはシーンルートを選んでください"}
        ,{L"Đã nhập giá trị · Ctrl+Z: hoàn tác",L"値を入力しました・Ctrl+Z: 元に戻す"}
        ,{L"Tên quá dài · Tối đa 63 ký tự UTF-16",L"名前が長すぎます・UTF-16で最大63文字です"}
        ,{L"Tên không được chứa xuống dòng hoặc ký tự điều khiển",L"名前に改行や制御文字は使用できません"}
        ,{L"Tên có ký tự Unicode không hợp lệ",L"名前に無効なUnicode文字が含まれています"}
        ,{L"Đã đổi tên · Ctrl+Z: hoàn tác",L"名前を変更しました・Ctrl+Z: 元に戻す"}
        ,{L"Không mở được ô nhập · Giữ nguyên cảnh",L"入力欄を開けません・シーンを維持しました"}
        ,{L"Enter: xác nhận · Esc: hủy · Ctrl+S: xác nhận và lưu",L"Enter: 確定・Esc: キャンセル・Ctrl+S: 確定して保存"}
        ,{L"Đã hủy nhập · Cảnh được giữ nguyên",L"入力をキャンセルしました・シーンを維持しました"}
        ,{L"Đối tượng đã đổi · Mở lại ô cần nhập",L"対象が変更されました・入力欄を開き直してください"}
        ,{L"Ô nhập không còn hợp lệ · Cảnh được giữ nguyên",L"入力欄が無効です・シーンを維持しました"}
        ,{L"Hoàn tất chuyển đổi IME trước khi xác nhận",L"IMEの変換を完了してから確定してください"}
        ,{L"Số chưa hợp lệ · Ví dụ: -12.5 hoặc 0,25",L"数値が無効です・例: -12.5 または 0,25"}
        ,{L"Không tiếp tục được ô nhập · Cảnh được giữ nguyên",L"入力を続行できません・シーンを維持しました"}
        ,{L"Xác nhận hoặc hủy ô nhập trước khi chuyển cảnh",L"シーンを切り替える前に入力を確定またはキャンセルしてください"}
        ,{L"Đang nhập",L"入力中"}
        ,{L"Tên mặc định",L"既定の名前"}
        ,{L"Bấm tên hoặc F2 để đổi tên đối tượng",L"名前をクリック、またはF2で名前を変更"}
        ,{L"Đổi tên đối tượng",L"オブジェクト名を変更"}
        ,{L"Nhập giá trị trực tiếp",L"数値を直接入力"}
        ,{L"Để trống để trở về tên mặc định · Tối đa 63 ký tự UTF-16",L"空欄で既定名に戻す・UTF-16で最大63文字"}
        ,{L"Giới hạn: %s đến %s",L"範囲: %s ～ %s"}
        ,{L"Xác nhận",L"確定"}
        ,{L"Hủy nhập",L"入力をキャンセル"}
        ,{L"Hỗ trợ tên tiếng Việt và tiếng Nhật",L"ベトナム語と日本語の名前に対応"}
        ,{L"Dấu chấm hoặc phẩy thập phân · Có thể nhập số mũ",L"小数点はドットまたはカンマ・指数表記も使用できます"}
    };
    for(const auto& word:words)if(std::wcscmp(vietnamese,word.vi)==0)return word.ja;
    return vietnamese;
}

bool StudioText::load(const std::filesystem::path& path)
{
    std::ifstream input(path);int value=-1;std::string extra;
    if(!(input>>value) || (value!=0 && value!=1) || (input>>extra))return false;
    japanese_=value==1;return true;
}

bool StudioText::save(const std::filesystem::path& path) const
{
    std::ofstream output(path);output<<(japanese_?1:0)<<'\n';output.flush();return output.good();
}
