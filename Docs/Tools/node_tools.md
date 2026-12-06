---
id: spirrow-unrealwise:tools-node
title: Tool Docs Node Tools
product: spirrow-unrealwise
type: reference
status: active
version: 1.0
created: 2025-03-29
last_verified: 2026-09-10
supersedes: []
related: []
keywords: [ツール, ノード, リファレンス]
legacy_drive_id: [16WhgK0QvYtyX69hd1szq7JgUJoiifrQdodcYUHcacVE]
---

# Unreal MCP ノードツール

このドキュメントは、Unreal MCPで利用可能なBlueprintノードツールの詳細情報を提供します。

## 概要

ノードツールを使用すると、Blueprintグラフのノードと接続をプログラマティックに操作できます。イベントノード、関数ノード、変数の追加、ノード間の接続作成などが可能です。

## 基本ノードツール

### add_blueprint_event_node

Blueprintのイベントグラフにイベントノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `event_name` (string) - イベント名。標準イベントには 'Receive' プレフィックスを使用 (例: 'ReceiveBeginPlay', 'ReceiveTick')
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - Blueprintが配置されているコンテンツブラウザパス (デフォルト: "/Game/Blueprints")
- `rationale` (string, optional) - ナレッジベース用の設計根拠

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
add_blueprint_event_node(
    blueprint_name="BP_MyActor",
    event_name="ReceiveBeginPlay",
    node_position=[100, 100],
    path="/Game/Blueprints"
)
```

### add_custom_event

イベントグラフに Custom Event ノードを追加します。`delegate_node_id` と `delegate_pin` を渡すと、エディタでデリゲートピンからドラッグして「カスタムイベントを追加」を選んだときと同じく、そのピンのデリゲートのシグネチャを持つイベントを作り、イベントの `OutputDelegate` ピンをそのピンに接続します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `event_name` (string) - Custom Event の名前。Blueprint の既存のイベント・関数・グラフ・変数・コンポーネント、親クラスの関数と同じ名前 (大文字小文字は区別しない) はエラー
- `delegate_node_id` (string, optional) - デリゲート入力ピンを持つノードの ID。`delegate_pin` と組で渡す
- `delegate_pin` (string, optional) - そのノードのデリゲート入力ピン名 (例: `K2_SetTimerDelegate` の `Delegate`)
- `node_position` (array, optional) - [X, Y] 位置 (デフォルト: [0, 0])
- `graph_name` (string, optional) - イベントグラフ名。省略時はイベントグラフ。関数グラフはエラー
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- `node_id`, `node_class` (`K2Node_CustomEvent`), `event_name`, `graph_name`, `bound_to_delegate`
- 接続したときは `delegate_node_id`, `delegate_pin`, `signature` (シグネチャ関数のパス)
- `pins` - 新しいノードの全ピン (`name`, `direction`, `type`, `full_type`, `connected`)。シグネチャの引数は出力ピンとして並ぶので、そのまま `connect_blueprint_nodes` で先へつなげる

**エラー (ノードは追加されない):**
- ピンが無い: `1206` (`details.reason = pin_not_found`)
- デリゲート入力ピンではない / 既に接続済み: `1212` (`not_a_delegate_input_pin` / `pin_already_connected`)
- 名前が使用済み: `1217` (`custom_event_exists` / `event_exists` / `parent_function_exists` など)
- ノードが無い: `1210`、片方だけ渡した: `1002`、関数グラフ指定: `1212` (`not_an_event_graph`)

**例:**
```python
timer = add_blueprint_function_node(
    blueprint_name="BP_MyActor", target="KismetSystemLibrary",
    function_name="K2_SetTimerDelegate", node_position=[300, 0]
)
ev = add_custom_event(
    blueprint_name="BP_MyActor", event_name="OnTimer",
    delegate_node_id=timer["node_id"], delegate_pin="Delegate",
    node_position=[0, 300]
)
# ev["pins"] にシグネチャの引数 (例: Value) が出力ピンとして入る
```

### add_blueprint_input_action_node

Blueprintのイベントグラフにインプットアクションイベントノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `action_name` (string) - 応答するインプットアクション名
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
add_blueprint_input_action_node(
    blueprint_name="BP_MyActor",
    action_name="IA_Jump",
    node_position=[200, 200]
)
```

### add_blueprint_function_node

Blueprintのイベントグラフに関数呼び出しノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `target` (string) - 関数のターゲットオブジェクト (コンポーネント名または self)
- `function_name` (string) - 呼び出す関数名
- `params` (object, optional) - 関数ノードに設定するパラメータ
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")
- `rationale` (string, optional) - ナレッジベース用の設計根拠

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
add_blueprint_function_node(
    blueprint_name="BP_MyActor",
    target="StaticMeshComponent",
    function_name="SetRelativeLocation",
    params={"NewLocation": [0, 0, 100]},
    node_position=[300, 300]
)
```

### connect_blueprint_nodes

Blueprintのイベントグラフ内で2つのノードを接続します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `source_node_id` (string) - ソースノードのID
- `source_pin` (string) - ソースノードの出力ピン名
- `target_node_id` (string) - ターゲットノードのID
- `target_pin` (string) - ターゲットノードの入力ピン名
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- 成功または失敗を示すレスポンス
- 変換ノードが自動で挿入された場合は `conversion_nodes_added` (挿入された数)

**動作:**
接続はグラフの schema を通して行われます (エディタでワイヤーをドラッグしたときと同じ)。
- 互換性の無いピン同士はエラーになり、エラー文に schema の理由が入ります
  - schema の理由はエディタの表示言語で返ります。判定には `details.reason` を使ってください: `source_pin_not_found` / `target_pin_not_found` / `schema_disallow` / `schema_failed`
  - `details` には `source_pin_type` / `target_pin_type` (ピンの型) と、渡したノード ID・ピン名も入ります
- ワイルドカードピン (Make Array / Make Set / Make Map) は接続先の型になります
- 型は違うが変換が存在する場合 (int → string など)、変換ノードが間に挿入されます

**例:**
```python
connect_blueprint_nodes(
    blueprint_name="BP_MyActor",
    source_node_id="ABC123...",
    source_pin="then",
    target_node_id="DEF456...",
    target_pin="execute"
)
```

### add_blueprint_variable

Blueprintに変数を追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `variable_name` (string) - 変数名
- `variable_type` (string) - 変数の型。下の「変数タイプ」を参照 (コンテナ `Array<T>` / `Set<T>` / `Map<K,V>` を含む)
- `is_exposed` (boolean, optional) - エディタに変数を公開するか (デフォルト: false)
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")
- `rationale` (string, optional) - ナレッジベース用の設計根拠

**戻り値:**
- 成功または失敗を示すレスポンス

**例:**
```python
add_blueprint_variable(
    blueprint_name="BP_MyActor",
    variable_name="Health",
    variable_type="Float",
    is_exposed=True
)
```

### add_blueprint_get_self_component_reference

現在のBlueprintが所有するコンポーネントへの参照を取得するノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `component_name` (string) - 参照を取得するコンポーネント名
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
add_blueprint_get_self_component_reference(
    blueprint_name="BP_MyActor",
    component_name="StaticMeshComponent",
    node_position=[400, 400]
)
```

### add_blueprint_self_reference

Blueprintのイベントグラフに 'Get Self' ノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
add_blueprint_self_reference(
    blueprint_name="BP_MyActor",
    node_position=[500, 500]
)
```

### find_blueprint_nodes

Blueprintのイベントグラフ内でノードを検索します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_type` (string, optional) - 検索するノードタイプ (Event, Function, Variable, など)
- `event_type` (string, optional) - 検索する特定のイベント名。エディタ上の名前 (`BeginPlay`, `Event BeginPlay`) と内部名 (`ReceiveBeginPlay`) のどちらでも可。大文字小文字と空白は無視
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- 見つかったノードIDの配列と成功ステータスを含むレスポンス

**例:**
```python
find_blueprint_nodes(
    blueprint_name="BP_MyActor",
    node_type="Event",
    event_type="ReceiveBeginPlay"
)
```

---

## ノード操作ツール

これらのツールは、Blueprintグラフの高度なノード操作機能を提供します。

### set_node_pin_value

ノードのピンにデフォルト値を設定します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_id` (string) - ノードのGUID (find_blueprint_nodesまたはノード作成から取得)
- `pin_name` (string) - 設定するピン名 (例: PrintStringの "InString")
- `pin_value` (string) - ピンに設定する値
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- 成功または失敗を示すレスポンス

**サポートされているピンタイプ:**
- String / Text
- Integer
- Float / Real
- Boolean
- Name

**例:**
```python
# PrintStringノードのメッセージを設定
set_node_pin_value(
    blueprint_name="BP_Test",
    node_id="ABC123...",
    pin_name="InString",
    pin_value="Hello World!"
)

# 整数値を設定
set_node_pin_value(
    blueprint_name="BP_Test",
    node_id="DEF456...",
    pin_name="Count",
    pin_value="42"
)
```

### add_variable_get_node

変数の値を取得するVariable Getノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `variable_name` (string) - 取得する変数名 (Blueprint内に存在する必要があります)
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
# まず変数を作成
add_blueprint_variable(
    blueprint_name="BP_Test",
    variable_name="Health",
    variable_type="Float"
)

# 次にGetノードを追加
add_variable_get_node(
    blueprint_name="BP_Test",
    variable_name="Health",
    node_position=[200, 100]
)
```

### add_variable_set_node

変数に値を代入するVariable Setノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `variable_name` (string) - 設定する変数名 (Blueprint内に存在する必要があります)
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**例:**
```python
# まず変数を作成
add_blueprint_variable(
    blueprint_name="BP_Test",
    variable_name="Health",
    variable_type="Float"
)

# 次にSetノードを追加
add_variable_set_node(
    blueprint_name="BP_Test",
    variable_name="Health",
    node_position=[400, 100]
)
```

### add_branch_node

条件分岐用のBranch (if/else) ノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと成功ステータスを含むレスポンス

**ピン:**
- **入力:**
  - `execute` - 実行入力
  - `Condition` - 評価するBoolean条件
- **出力:**
  - `True` - 条件がtrueの場合はここで実行が続行
  - `False` - 条件がfalseの場合はここで実行が続行

**例:**
```python
add_branch_node(
    blueprint_name="BP_Test",
    node_position=[600, 100]
)
```

### delete_blueprint_node

Blueprintのイベントグラフからノードを削除します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_id` (string) - 削除するノードのGUID
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- 成功または失敗を示すレスポンス

**注意:** ノードへの/からのすべての接続は削除前に切断されます。

**例:**
```python
delete_blueprint_node(
    blueprint_name="BP_Test",
    node_id="ABC123...",
    path="/Game/Blueprints"
)
```

### move_blueprint_node

Blueprintグラフ内でノードを新しい位置に移動します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `node_id` (string) - 移動するノードのGUID
- `position` (array) - ノードの新しい [X, Y] 位置
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- 新しい位置と成功ステータスを含むレスポンス

**例:**
```python
move_blueprint_node(
    blueprint_name="BP_Test",
    node_id="ABC123...",
    position=[1000, 300]
)
```

### add_make_container_node

Make Array / Make Set / Make Map ノードを追加します。配列・Set・Map を引数に取る関数へ値を渡すときに使います。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `container` (string) - `array` / `set` / `map`
- `num_entries` (int, optional) - 要素数 (map はキーと値の組の数)。1〜64 (デフォルト: 1)
- `element_type` (string, optional) - array / set の要素の型
- `key_type` / `value_type` (string, optional) - map のキーと値の型 (両方指定するか、両方省略)
- `node_position` (array, optional) - [X, Y] 位置
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

型を省略するとピンはワイルドカードになり、`connect_blueprint_nodes` で型のあるピンに繋いだ時点で型が決まります。

**戻り値:**
- `node_id`, `node_class`, `input_pins` (入力ピン名の配列), `output_pin`, `output_type`, `typed`
- ピン名: array / set は `[0]`, `[1]`, ...、map は `Key 0`, `Value 0`, `Key 1`, ...。出力は `Array` / `Set` / `Map`

**例:**
```python
add_make_container_node(
    blueprint_name="BP_Test",
    container="map",
    key_type="String",
    value_type="Vector",
    num_entries=2
)
```

---

## 制御フロー＆ユーティリティツール

これらのツールは、Blueprintグラフ用の制御フローノードとユーティリティ機能を提供します。

### add_sequence_node

複数のブランチを順番に実行するSequenceノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `num_outputs` (integer, optional) - 出力実行ピンの数 (2-10, デフォルト: 2)
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと出力数を含むレスポンス

**ピン:**
- **入力:**
  - `execute` - 実行入力
- **出力:**
  - `then_0`, `then_1`, `then_2`, ... - 順次実行される出力

**例:**
```python
add_sequence_node(
    blueprint_name="BP_Test",
    num_outputs=3,
    node_position=[200, 0]
)
```

### add_delay_node

時間遅延実行用のDelayノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `duration` (float, optional) - 遅延時間（秒） (デフォルト: 1.0)
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと遅延時間を含むレスポンス

**ピン:**
- **入力:**
  - `execute` - 実行入力
  - `Duration` - 遅延時間（秒）のFloat値
- **出力:**
  - `then` - 遅延後に発火 (エディタでは "Completed" とラベル表示)

**例:**
```python
add_delay_node(
    blueprint_name="BP_Test",
    duration=2.5,
    node_position=[400, 0]
)
```

### add_foreach_loop_node

**ステータス:** 🚫 **非推奨 (DEPRECATED)**

ForEachループはBlueprintマクロとして実装されており、プログラマティックに追加できません。

**代替手段:** イテレーション処理には `add_forloop_with_break_node` を使用してください。

**詳細:**
- ForEachLoopは `/Engine/EditorBlueprintResources/StandardMacros` に保存されているマクロです
- Unreal Engine 5.7では、マクロノードはプログラマティックな追加に必要なメタデータを持っていません
- 配列要素のイテレーションには、代わりにForLoopWithBreakノードを使用できます

### add_forloop_with_break_node

指定回数だけイテレーションするForLoopWithBreakノードを追加します。

**ステータス:** ✅ **実装済み** (UE 5.7対応)

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `first_index` (integer, optional) - 開始インデックス (デフォルト: 0)
- `last_index` (integer, optional) - 終了インデックス (デフォルト: 10)
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードID、first_index、last_indexを含むレスポンス

**ピン:**
- **入力:**
  - `execute` - 実行入力
  - `FirstIndex` - 開始インデックス
  - `LastIndex` - 終了インデックス
  - `Break` - ループから抜けるために接続
- **出力:**
  - `LoopBody` - 各イテレーションで発火
  - `Index` - 現在のループインデックス
  - `Completed` - ループ完了時に発火

**実装の詳細:**
- `UK2Node_MacroInstance` を使用してStandardMacrosからロード
- UE 5.7で完全にテスト済み
- ノードGUID生成とピン初期化を含む適切な初期化シーケンス実装済み

**例:**
```python
# 0から5まで（合計6回）ループ
add_forloop_with_break_node(
    blueprint_name="BP_Test",
    first_index=0,
    last_index=5,
    node_position=[200, 0]
)
```

**配列イテレーションの使用例:**
```python
# 1. Blueprint作成と配列変数追加
create_blueprint(name="BP_ArrayTest", parent_class="Actor")
add_blueprint_variable(
    blueprint_name="BP_ArrayTest",
    variable_name="MyArray",
    variable_type="Integer"  # 配列型として設定
)

# 2. BeginPlayイベント追加
event = add_blueprint_event_node(
    blueprint_name="BP_ArrayTest",
    event_name="ReceiveBeginPlay"
)

# 3. 配列の長さを取得（Length関数）
length_node = add_blueprint_function_node(
    blueprint_name="BP_ArrayTest",
    target="self",
    function_name="Length",  # 配列の長さを取得
    node_position=[200, 0]
)

# 4. ForLoopWithBreakノード追加
loop = add_forloop_with_break_node(
    blueprint_name="BP_ArrayTest",
    first_index=0,
    last_index=0,  # LastIndexピンに配列長-1を接続
    node_position=[400, 0]
)

# 5. LastIndexピンに配列長を接続
# (Length - 1をLastIndexに接続する減算ノードが必要)
```

### add_print_string_node

デバッグ出力用のPrintStringノードを追加します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `message` (string, optional) - 印刷するデフォルトメッセージ (デフォルト: "Hello")
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDとメッセージを含むレスポンス

**ピン:**
- **入力:**
  - `execute` - 実行入力
  - `InString` - 印刷する文字列
  - `bPrintToScreen` - 画面に印刷するか (デフォルト: true)
  - `bPrintToLog` - ログに印刷するか (デフォルト: true)
  - `TextColor` - 画面テキストの色
  - `Duration` - 画面に表示する時間
- **出力:**
  - `then` - 実行が続行

**例:**
```python
add_print_string_node(
    blueprint_name="BP_Test",
    message="Hello from MCP!",
    node_position=[600, 0]
)
```

### add_math_node

数学演算ノード (Add, Subtract, Multiply, Divide) を追加します。

**ステータス:** ✅ **実装済み** (UE 5.7対応 - DoubleDouble関数使用)

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `operation` (string) - 演算の種類 ("Add", "Subtract", "Multiply", "Divide")
- `value_type` (string) - 値の型 ("Float", "Integer")
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと演算情報を含むレスポンス

**実装の詳細:**
- UE 5.7では浮動小数点がfloatからdoubleに変更
- `Add_DoubleDouble`, `Subtract_DoubleDouble`, `Multiply_DoubleDouble`, `Divide_DoubleDouble` を使用
- 整数演算には `Add_IntInt`, `Subtract_IntInt`, `Multiply_IntInt`, `Divide_IntInt` を使用
- `UKismetMathLibrary::FindFunctionByName` で関数を検索
- `SetExternalMember` でK2Node関数参照を設定

**例:**
```python
# Float加算ノード追加
add_math_node(
    blueprint_name="BP_Test",
    operation="Add",
    value_type="Float",
    node_position=[200, 0]
)

# Integer乗算ノード追加
add_math_node(
    blueprint_name="BP_Test",
    operation="Multiply",
    value_type="Integer",
    node_position=[200, 100]
)
```

### add_comparison_node

比較ノード (Greater, Less, Equal, など) を追加します。

**ステータス:** ✅ **実装済み** (UE 5.7対応 - DoubleDouble関数使用)

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `operation` (string) - 比較の種類 ("Greater", "Less", "Equal", "NotEqual", "GreaterEqual", "LessEqual")
- `value_type` (string) - 値の型 ("Float", "Integer")
- `node_position` (array, optional) - グラフ内の [X, Y] 位置 (デフォルト: [0, 0])
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- ノードIDと比較情報を含むレスポンス

**実装の詳細:**
- UE 5.7のdouble型に対応した関数名を使用
- Float比較: `Greater_DoubleDouble`, `Less_DoubleDouble`, `Equal_DoubleDouble`, など
- Integer比較: `Greater_IntInt`, `Less_IntInt`, `Equal_IntInt`, など
- `UKismetMathLibrary::FindFunctionByName` と `SetExternalMember` を使用

**例:**
```python
# Float比較ノード追加 (A > B)
add_comparison_node(
    blueprint_name="BP_Test",
    operation="Greater",
    value_type="Float",
    node_position=[300, 0]
)

# Integer等価比較ノード追加 (A == B)
add_comparison_node(
    blueprint_name="BP_Test",
    operation="Equal",
    value_type="Integer",
    node_position=[300, 100]
)
```

---

## 関数グラフツール

イベントグラフ以外のグラフ (関数グラフ) を作り、その中にノードを置くためのツールです。

### graph_name パラメータ

`add_blueprint_event_node` と `add_blueprint_input_action_node` を除くすべてのノード系コマンドは、任意の `graph_name` を受け取ります。

- 省略: イベントグラフが対象 (従来どおり)
- 指定: その名前の関数グラフが対象。`add_function_graph` / `add_function_override` が返す `graph_name` を渡します
- 存在しない名前はエラーになり、エラー文に Blueprint が持つグラフの一覧が入ります

ノード ID はグラフごとに探されるため、関数グラフ内のノードを操作するときは毎回 `graph_name` を付けてください。

### add_function_graph

型つきの入力・出力を持つユーザー定義関数を作ります。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `function_name` (string) - 関数名 (グラフ名にもなる)
- `inputs` (array, optional) - `[{"name": "Base", "type": "Integer"}, ...]`。型は `add_blueprint_variable` と同じ
- `outputs` (array, optional) - 同じ形式。空でなければ結果ノードが作られる
- `is_pure` (boolean, optional) - 純粋関数にするか (デフォルト: false)
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- `graph_name`, `entry_node_id`, `entry_pins`, `result_node_id`, `result_pins`
- 関数の入力は **エントリノードの出力ピン**、関数の出力は **結果ノードの入力ピン** です

**例:**
```python
fn = add_function_graph(
    blueprint_name="BP_Test",
    function_name="ComputeScore",
    inputs=[{"name": "Base", "type": "Integer"}, {"name": "Bonus", "type": "Integer"}],
    outputs=[{"name": "Total", "type": "Integer"}]
)
add = add_blueprint_function_node(
    blueprint_name="BP_Test", graph_name=fn["graph_name"],
    target="KismetMathLibrary", function_name="Add_IntInt"
)
connect_blueprint_nodes(
    blueprint_name="BP_Test", graph_name=fn["graph_name"],
    source_node_id=fn["entry_node_id"], source_pin="Base",
    target_node_id=add["node_id"], target_pin="A"
)
```

### add_function_override

親クラス (またはインターフェース) の関数のうち、**戻り値や out 引数を持つもの**を関数グラフで override します。エディタの「関数をオーバーライド」と同じ操作です。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `function_name` (string) - override する関数。関数名 (`CanJumpInternal`) でもエディタ上の名前 (`CanJump`) でも可
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- `add_function_graph` と同じ形式に加えて `is_override: true`, `parent_class`
- エントリノードと結果ノードは親関数のシグネチャを持ちます

**注意:**
- 戻り値も out 引数も無い関数は event ノードで override するものなので、このコマンドはエラーを返します。`add_blueprint_event_node` を使ってください
- 既に override 済みの関数、親クラスに無い関数はエラーになります

**例:**
```python
ov = add_function_override(blueprint_name="BP_MyCharacter", function_name="CanJumpInternal")
set_node_pin_value(
    blueprint_name="BP_MyCharacter", graph_name=ov["graph_name"],
    node_id=ov["result_node_id"], pin_name="ReturnValue", pin_value="true"
)
```

### list_blueprint_graphs

Blueprint が持つグラフの一覧を返します。

**パラメータ:**
- `blueprint_name` (string) - 対象のBlueprint名
- `path` (string, optional) - コンテンツブラウザパス (デフォルト: "/Game/Blueprints")

**戻り値:**
- `graphs`: `[{"graph_name": "EventGraph", "graph_type": "event", "node_count": 3}, ...]`。`graph_type` は `event` / `function` / `macro`

---

## 制御フローワークフロー例

SequenceノードとDelayノードを使用した例:

```python
# 1. Blueprint作成
create_blueprint(
    name="BP_SequenceDemo",
    parent_class="Actor",
    path="/Game/Blueprints"
)

# 2. BeginPlayイベント追加
event_result = add_blueprint_event_node(
    blueprint_name="BP_SequenceDemo",
    event_name="ReceiveBeginPlay",
    node_position=[0, 0]
)

# 3. 3つの出力を持つSequenceノード追加
sequence_result = add_sequence_node(
    blueprint_name="BP_SequenceDemo",
    num_outputs=3,
    node_position=[300, 0]
)

# 4. BeginPlayをSequenceに接続
connect_blueprint_nodes(
    blueprint_name="BP_SequenceDemo",
    source_node_id=event_result["node_id"],
    source_pin="then",
    target_node_id=sequence_result["node_id"],
    target_pin="execute"
)

# 5. 最初の出力用にPrintString追加
print1_result = add_print_string_node(
    blueprint_name="BP_SequenceDemo",
    message="ステップ1: 即座に実行",
    node_position=[600, 0]
)

# 6. 2番目の出力用にDelayノード追加
delay_result = add_delay_node(
    blueprint_name="BP_SequenceDemo",
    duration=2.0,
    node_position=[600, 150]
)

# 7. 遅延後のPrintString追加
print2_result = add_print_string_node(
    blueprint_name="BP_SequenceDemo",
    message="ステップ2: 2秒後に実行",
    node_position=[900, 150]
)

# 8. 3番目の出力用にPrintString追加
print3_result = add_print_string_node(
    blueprint_name="BP_SequenceDemo",
    message="ステップ3: これも即座に実行",
    node_position=[600, 300]
)

# 9. Sequence出力を接続
connect_blueprint_nodes(
    blueprint_name="BP_SequenceDemo",
    source_node_id=sequence_result["node_id"],
    source_pin="then_0",
    target_node_id=print1_result["node_id"],
    target_pin="execute"
)

connect_blueprint_nodes(
    blueprint_name="BP_SequenceDemo",
    source_node_id=sequence_result["node_id"],
    source_pin="then_1",
    target_node_id=delay_result["node_id"],
    target_pin="execute"
)

connect_blueprint_nodes(
    blueprint_name="BP_SequenceDemo",
    source_node_id=delay_result["node_id"],
    source_pin="then",
    target_node_id=print2_result["node_id"],
    target_pin="execute"
)

connect_blueprint_nodes(
    blueprint_name="BP_SequenceDemo",
    source_node_id=sequence_result["node_id"],
    source_pin="then_2",
    target_node_id=print3_result["node_id"],
    target_pin="execute"
)

# 10. コンパイル
compile_blueprint(
    blueprint_name="BP_SequenceDemo",
    path="/Game/Blueprints"
)
```

---

## 完全なワークフロー例

変数とロジックを使用したBlueprintの作成例:

```python
# 1. Blueprint作成
create_blueprint(
    name="BP_HealthSystem",
    parent_class="Actor",
    path="/Game/Blueprints"
)

# 2. 変数追加
add_blueprint_variable(
    blueprint_name="BP_HealthSystem",
    variable_name="CurrentHealth",
    variable_type="Float",
    path="/Game/Blueprints"
)

add_blueprint_variable(
    blueprint_name="BP_HealthSystem",
    variable_name="MaxHealth",
    variable_type="Float",
    path="/Game/Blueprints"
)

add_blueprint_variable(
    blueprint_name="BP_HealthSystem",
    variable_name="IsDead",
    variable_type="Boolean",
    path="/Game/Blueprints"
)

# 3. BeginPlayイベント追加
event_result = add_blueprint_event_node(
    blueprint_name="BP_HealthSystem",
    event_name="ReceiveBeginPlay",
    node_position=[0, 0],
    path="/Game/Blueprints"
)

# 4. ヘルス初期化用の変数Setノード追加
set_result = add_variable_set_node(
    blueprint_name="BP_HealthSystem",
    variable_name="CurrentHealth",
    node_position=[300, 0],
    path="/Game/Blueprints"
)

# 5. Setノードに初期値設定
set_node_pin_value(
    blueprint_name="BP_HealthSystem",
    node_id=set_result["node_id"],
    pin_name="CurrentHealth",
    pin_value="100.0",
    path="/Game/Blueprints"
)

# 6. BeginPlayをSetノードに接続
connect_blueprint_nodes(
    blueprint_name="BP_HealthSystem",
    source_node_id=event_result["node_id"],
    source_pin="then",
    target_node_id=set_result["node_id"],
    target_pin="execute",
    path="/Game/Blueprints"
)

# 7. 死亡チェック用のBranchノード追加
branch_result = add_branch_node(
    blueprint_name="BP_HealthSystem",
    node_position=[600, 0],
    path="/Game/Blueprints"
)

# 8. ヘルスチェック用の変数Getノード追加
get_result = add_variable_get_node(
    blueprint_name="BP_HealthSystem",
    variable_name="CurrentHealth",
    node_position=[400, 100],
    path="/Game/Blueprints"
)

# 9. Blueprintをコンパイル
compile_blueprint(
    blueprint_name="BP_HealthSystem",
    path="/Game/Blueprints"
)
```

---

## エラーハンドリング

すべてのコマンドレスポンスには、操作が成功したかどうかを示すstatusフィールドが含まれます:

**成功レスポンス:**
```json
{
  "status": "success",
  "result": {
    "node_id": "ABC123...",
    "variable_name": "Health"
  }
}
```

**エラーレスポンス:**
```json
{
  "status": "error",
  "error": "Variable not found in blueprint: Health"
}
```

---

## 型リファレンス

### ノードタイプ

`find_blueprint_nodes` コマンドで使用される一般的なノードタイプ:

- `Event` - イベントノード (BeginPlay, Tick, など)
- `Function` - 関数呼び出しノード
- `Variable` - 変数ノード
- `Component` - コンポーネント参照ノード
- `Self` - Self参照ノード

### 変数タイプ

`add_blueprint_variable` コマンドで使用される一般的な変数タイプ:

- `Boolean` - True/false値
- `Byte` / `Integer` (`Int`) / `Int64` - 整数
- `Float` - 浮動小数点数 (エディタの Float と同じ倍精度)。単精度は `Float32`
- `String` / `Name` / `Text` - 文字列系
- struct の名前 - `Vector`, `Rotator`, `Transform`, 自作の struct など (`F` 接頭辞はあってもなくてもよい)
- enum の名前 - `ECollisionChannel` など
- クラスの名前 - `Actor` など。そのクラスのオブジェクト参照になる
- `Object<Class>` / `Class<Class>` / `SoftObject<Class>` / `SoftClass<Class>` - 参照の種類を明示
- `Array<T>` / `Set<T>` / `Map<K,V>` - コンテナ。例 `Array<Integer>`, `Map<String,Vector>` (入れ子は不可)

struct / enum / クラスは、素の名前のほかフルパス (`/Script/Module.Name`) でも指定できます。

### ピン名

Blueprintノードで使用される一般的なピン名:

| ノードタイプ | 入力ピン | 出力ピン |
|------------|---------|---------|
| Event | - | `then`, 戻り値 |
| Branch | `execute`, `Condition` | `True`, `False` |
| Set Variable | `execute`, 変数値 | `then`, 変数値 |
| Get Variable | - | 変数値 |
| Function Call | `execute`, パラメータ | `then`, 戻り値 |
| Math (Add/Subtract/etc) | `execute`, `A`, `B` | `then`, `ReturnValue` |
| Comparison (Greater/Less/etc) | `A`, `B` | `ReturnValue` (Boolean) |
| ForLoopWithBreak | `execute`, `FirstIndex`, `LastIndex`, `Break` | `LoopBody`, `Index`, `Completed` |

---

## 実装ステータス

### ✅ 完全実装済み
- 基本ノード操作 (Event, Function, Variable, Connection)
- ノード操作ツール (Set Pin Value, Get/Set Variable, Branch, Delete, Move)
- 制御フローノード (Sequence, Delay, ForLoopWithBreak, PrintString)
- 数学・比較ノード (Math, Comparison) - UE 5.7対応済み

### 🚫 非推奨
- `add_foreach_loop_node` - Blueprintマクロのため実装不可。`add_forloop_with_break_node` を使用してください。

### 技術的な注意事項

**UE 5.7 互換性:**
- Math/Comparisonノードはfloat→double型変更に対応
- `FloatFloat` 関数から `DoubleDouble` 関数に変更
- `FindFunctionByName` による実行時関数検索を使用

**ノード初期化シーケンス:**
適切なノードGUID生成のため、以下の順序が必要:
1. `AddNode()` - グラフにノード追加
2. `CreateNewGuid()` - 固有のGUID生成
3. `PostPlacedNewNode()` - 配置後の初期化
4. `AllocateDefaultPins()` - ピン作成
