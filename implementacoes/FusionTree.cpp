// Ulisses Paixão Cordeiro
// Fusion Tree

// A classe FusionTree implementa uma FusionTree baseada em uma B-Tree,
// utilizando das técnicas da classe WLP para manipulação de bits

#include <bits/stdc++.h>
#include "WLP.hpp"

using boost::multiprecision::uint128_t; 

using namespace std;

class FusionNode{
public:
    // Vetor com as chaves de um nó
    vector<uint128_t> keys;

    // Número de chaves no nó, k.
    int num_keys;

    // Vetor que contém os índices dos bits importantes de um nó, que diferenciam suas chaves.
    vector<int> important_bits;

    // Número de bits importantes de um nó, r.
    int num_important_bits;

    // B: bitstring em que todo bit de índice b_i vale 1 e o restante vale zero
    // b_0, b_1, ... , b_{r-1} são os índices dos bits importantes das chaves do nó n, que as diferenciam
    // salvamos esse índices no vetor important_bits
    uint128_t B;

    // Vetor com os sketches aproximados de cada chave de um nó
    vector<uint128_t> sketches;

    // Palavra contendo todos os sketches de um nó espaçados por um bit 0
    uint128_t sketches_word;

    // Tamanho do sketch aproximado, será O(r^4)
    int sketch_size;

    // Vetor que aponta para os filhos do nó
    vector<FusionNode*> children;

    // Diz se o nó é uma folha ou não
    bool isLeaf;

    FusionNode(int max_keys) {
        keys.resize(max_keys); 
        sketches.resize(max_keys);

        // Pode existir um filho "entre" cada par de chaves,
        // portanto alocamos k + 1 espaços para filhos.
        children.resize(max_keys + 1);
        
        // O número máximo de chaves em um nó é k = max_keys.
        // O número de bits importantes, que diferenciam as chaves do nó, é r < k. 
        // Portanto, vamos alocar k - 1 posições.
        important_bits.resize(max_keys - 1);

        num_keys = 0;
        isLeaf = true;
    }

    // Imprime as chaves de um nó com a indentação determinada
    void PrintNode(const std::string& indent = ""){
        cout << indent;
        for (int i = 0; i < this->num_keys; i++)
            cout << this->keys[i] << " ";
        cout << "\n";
    }
};

class FusionTree {
private:

    // Tamanho da palavra
    int W;
    // Número max de chaves
    int k;
    // Debug das etapas de inicialização da B-Tree
    int BTreeDebug;
    // Debug das etapas de predecessor/sucessor
    int SearchDebug;
    // Debug das etapas de sketching
    int SketchDebug;
    // Classe com as técnicas de Word-Level Parallelism
    WLP* wlp;
    // Raiz da Fusion Tree
    FusionNode* root;

    // Vetor pré-calculado de forma que bit_set_in[idx] é uma bitstring em que apenas o bit
    // de índice idx está setado.
    vector<uint128_t> bit_set_in;

    // Dado um nó "b", seu i-ésimo filho "a" está com a capacidade máxima de chaves,
    // então o dividimos em dois.
    //     b            b
    //    /            / \
    //   a            a   c
    void SplitChild(FusionNode* b, int i){
        FusionNode* c = new FusionNode(k);
        FusionNode* a = b->children[i];

        if (BTreeDebug){
            cout << "SPLIT CHIL\n";
            cout << "b: ";
            b->PrintNode();
            cout << "a: ";
            a->PrintNode();
        }

        c->isLeaf = a->isLeaf;

        // Nó a tem k chaves. Se não é folha, tem k+1 filhos.
        // Definimos que k = 2t - 1, então queremos reduzir
        // a para t filhos (e portanto t-1 chaves).
        int t = floor((k+1)/2);

        // c terá também a mesma quantidade nova de chaves de a, t-1.
        // A exceção é o caso em que k é par, então um deles precisa ter uma chave a mais.
        // Arbitrariamente decidimos por c ter mais chaves.
        c->num_keys = (k%2 == 0)? t : t-1;

        // indices das chaves vão de 0 até 2t - 2
        // as chaves t até 2t-2 vão para c
        for (int j = 0; j <= t-1; j++)
            c->keys[j] = a->keys[j+t]; 

        if (!a->isLeaf){
            // indice dos filhos vao de 0 até 2t
            // os filhos t até 2t vão para c
            for (int j = 0; j <= t; j++)
                c->children[j] = a->children[j+t];
        }

        // a é reduzido para t-1 chaves
        a->num_keys = t-1;

        // indice dos filhos de b vão de 0 até num_keys
        // os filhos de índice i+1 até num_keys vão uma posição para frente
        for (int j = b->num_keys+1; j > i+1; j--){
            b->children[j] = b->children[j-1];
        }
        // novo filho alocado
        b->children[i+1] = c;

        // indice das chaves de b vao de 0 ate num_keys-1
        // as chaves de indice i até num_keys-1 vão uma posição pra frente
        for (int j = b->num_keys; j > i; j--){
            b->keys[j] = b->keys[j-1];
        }
        // chave que estava no meio de a, de índice t-1, é alocada para b
        b->keys[i] = a->keys[t-1];

        b->num_keys++;

        if (BTreeDebug){
            cout << "a: ";
            a->PrintNode();
            cout << "b: ";
            b->PrintNode();
            cout << "c: ";
            c->PrintNode();
        }
    }

    // Função recursiva para inserção de X em um nó n que não está cheio
    void InsertNonFull(FusionNode* n, uint128_t X){
        // i servirá como índice auxiliar para descobrirmos onde X se encaixa no nó
        int i = n->num_keys-1; 

        // se n é uma folha, inserimos X em n
        if (n->isLeaf) {
            // deslocamos as chaves menores que X uma posição para frente
            while(i >= 0 && X < n->keys[i]){
                n->keys[i+1] = n->keys[i];
                i--;
            }
            n->keys[i+1] = X;
            n->num_keys++;
            if (BTreeDebug){
                cout << "A chave " << X << " foi inserida no nó: ";
                n->PrintNode();
            }
        }
        // se não é uma folha, vamos seguir a busca por uma folha
        else {
            // descobrimos qual subárvore de n devemos descer
            while(i >= 0 && X < n->keys[i]){
                i--;
            }
            i++;

            // se o filho que iríamos descer está cheio, já fazemos seu split
            if (n->children[i]->num_keys == k){
                SplitChild(n,i);
                // agora temos um novo filho ao lado daquele que estava cheio,
                // então precisamos checar essa nova chave para saber se
                // devemos descer na subárvore do filho novo
                if (X > n->keys[i])
                    i++;
            }
            InsertNonFull(n->children[i],X);
        }

    }

    // Tenta inserir na raiz da Fusion Tree n a chave X 
    void Insert(FusionNode* n, uint128_t X){
        // se o nó n está com a quantidade máxima de chaves, precisamos dividí-lo
        // criamos um pai s para n, e fazemos a rotina de split 
        if (n->num_keys == k){
            FusionNode* s = new FusionNode(k);
            root = s;
            s->isLeaf = false;
            s->children[0] = n;
            SplitChild(s,0);
            // Após o split, seguimos recursivamente com a inserção.
            // Agora com a certeza de que o nó não está cheio, chamamos a outra rotina
            InsertNonFull(s,X);
        }
        else InsertNonFull(n,X);
    }

    // Calcula o sketch aproximado de uma chave X contida no nó n
    uint128_t ApproxSketching(FusionNode* n, uint128_t X){
        // X': bitstring que preserva apenas os bits importantes de X,
        // os de índice b_i. Portanto, fazemos B AND X.
        uint128_t X_ = n->B & X;
        if (SketchDebug){
            cout << "\nAPPROXIMATE SKETCHING\n";
            cout << "x: ";
            wlp->PrintWord(X,n->sketch_size);
            cout << "x': ";
            wlp->PrintWord(X_,n->sketch_size);
        }

        // Agora vamos usar um multiplicador M para espalhar os bits importantes de X
        // de forma previsível, fazendo x' vezes M.
        // O objetivo é obter uma compressão final de tamanho O(r^4) = O(W^(4/5))

        // M: bitstring que tem apenas os bits m_0, m_1, ... , m_{r-1} setados
        // Vamos escolher M de forma que:
        // (1) b_i + m_j são distintos mod r^3 para qualquer i e j
        // (2) b_0 + m_0 < b_1 + m_1 < ... < b_{r-1} + m_{r-1}, preservando a ordem dos bits importantes
        // (3) (b_{r-1} + m_{r-1}) - (b_0 + m_0) = O(r^4) = O(W^(4/5)), para que o tamanho da compressão seja pequeno
        int* m_indices = new int [n->num_important_bits];

        // pré-calculamos r^3
        int r_3rd_power = n->num_important_bits * n->num_important_bits * n->num_important_bits;

        // a bitstring forbidden tem bits setados nas posições que não podemos usar como m_j,
        // pois causariam colisões com os outros b_i e m_j, para qualquer i,j
        uint128_t forbidden = 0;

        // Para cada bit importante b_i
        for (int i = 0; i < n->num_important_bits; i++){
            // vamos escolher seu par m_i
            // para isso, vamos percorrer forbidden buscando um bit que não dê conflitos
            for (int idx = 0; idx < r_3rd_power; idx++){
                // se encontramos um posição que não vai dar colisão, vamos usá-la
                if (!(forbidden & bit_set_in[idx])){
                    // setamos então m_i como idx
                    m_indices[i] = idx;

                    // agora, precisamos marcar todas as posições que podem gerar colisões com esse novo m_i. 
                    // Ou seja, para quaisquer j,k,l temos que garantir que b_j + m_i != b_k + m_l 
                    // Vamos dizer que essa posição proibida m_l se chama p, então precisamos garantir que
                    // p != b_j + m_i - b_k para todo j,k (lembrando que i está fixo aqui, m_i = idx)
                    for (int j = 0; j < n->num_important_bits; j++){
                        for (int k = 0; k < n->num_important_bits; k++){
                            // pegamos apenas os índices positivos
                            if ((n->important_bits[j] + idx - n->important_bits[k]) >= 0)
                                forbidden = forbidden | bit_set_in[n->important_bits[j] + idx - n->important_bits[k]];
                        }
                    }

                    break;
                }
            }
        }

        // garantimos que b_i + m_j são distintos mod r^3 para qualquer i,j, garantindo (1)
        // agora vamos espalhar as somas b_i + m_i de forma que atenda (2) e (3)

        // Para isso, basicamente queremos deslocar cada m_i em ir^3. 
        // Subtraímos b_i para que seja cancelado na soma e evitamos erro de espaçamento.
        // Como não podemos lidar com números negativos, somamos antes o tamanho de palavra w.
        // Contudo, essa soma a mais pode nos deslocar além do intervalo desejado, então arredondamos
        // para baixo para o múltiplo mais próximo de r^3 (ou seja, pegamos o piso da divisão por r^3 e
        // em seguida multiplicamos por r^3)
        for (int i = 0; i < n->num_important_bits; i++){
            m_indices[i] = m_indices[i] + floor((W - n->important_bits[i] + i*r_3rd_power)/r_3rd_power)*r_3rd_power;
        }

        // Para formar M de fato, nos adiantamos em fazer um shift para direita de m_0 bits,
        // evitando que a multiplicação de x' por M ultrapasse o tamanho da palavra, mantendo
        // o resultado apenas nos bits de 0 até O(r^4)
        uint128_t M = 0;
        for (int i = 0; i < n->num_important_bits; i++){
            M = M | (1 << (m_indices[i] - m_indices[0]));
        }

        // Também para evitar essa ultrapassagem, fazemo um shift em x' de b_0 bits
        X_ = X_ >> n->important_bits[0];

        // Por fim, podemos de fato fazer a multiplicação que nos dará b_i+m_i espaçados como gostaríamos
        uint128_t sketch = M * X_;

        // Queremos uma máscara que preserva apenas os bits que nos interessam, lembrando do shift em b_0 + m_0
        uint128_t SketchMask = 0;
        for (int i = 0; i < n->num_important_bits; i++){
            SketchMask = SketchMask | (1 << (n->important_bits[i] + m_indices[i] - (n->important_bits[0] + m_indices[0])));
        }

        if (SketchDebug){ 
            cout << "SktchMask: ";
            wlp->PrintWord(SketchMask,n->sketch_size);
        }

        // Por fim, aplicamos essa máscara no nosso resultado
        // Esse é o sketch aproximado da chave X
        sketch = sketch & SketchMask;

        if (SketchDebug){
            cout << "Sketch(x): ";
            wlp->PrintWord(sketch,n->sketch_size);
        }

        return sketch;
    }

    // Rotina para o cálculo de B e preenchimento do vetor important_bits em relação ao nó n.
    // B é uma palavra que tem apenas os bits importantes, que diferenciam as chaves do nó n,
    // setados. Os índices desses bits são salvos no vetor important_bits
    // Esse pré-processamento leva tempo O(k^2).
    uint128_t CalculateB(FusionNode* n){
        uint128_t B = 0;

        // para cada chave de n, vamos buscar o primeiro bit, mais à esquerda
        // que a diferencia das outras chaves
        for (int i = 0; i < n->num_keys; i++){

            // no primeiro caso, comparamos apenas com a primeira chave
            int idx = wlp->MostSignificantBit(n->keys[i] ^ n->keys[0]);

            // depois seguimos comparando com as chaves menores que a atual (indice menor que o dela), 
            // procurando algum idx mais à direita, ou seja, menor
            for (int j = 1; j < i; j++){

                int temp = wlp->MostSignificantBit(n->keys[i] ^ n->keys[j]);

                if (temp < idx) idx = temp;
            }

            // precisamos salvar esse bit importante, acumulando o resultado em B
            // para isso, fazemos OR com uma bitstring que tem apenas o bit de índice idx setado
            if (idx >= 0) B = B | bit_set_in[idx];
        }

        // Salvamos por fim o índice dos bit importantes, os b_i
        // Isso tomará tempo proporcional ao número de bits importantes, r.
        // Ou seja, será O(k) pois r < k
        n->num_important_bits = 0;
        for (int i = 0; i < W; i++){
            // se o bit está setado, salvamos seu índice
            if (B & bit_set_in[i]){
                n->important_bits[n->num_important_bits] = i; 
                n->num_important_bits++;
            }
        }

        if (SketchDebug){
            cout << "B: ";
            wlp->PrintWord(B,k);
        }

        return B;
    }

    // Calcula o sketch aproximado de todas as chaves de um nó
    // Se chama recursivamente para percorrermos todos os nós
    void Sketching(FusionNode* n){
        if (SketchDebug){
            cout << "Chaves do nó" << "\n";
            for (int i=0; i < n->num_keys; i++){
                cout << i << ": ";
                wlp->PrintWord(n->keys[i],k);
            }
        }

        // Caso especial: nó com apenas uma chave
        // Fingimos que seu sketch é de apenas um bit, 0.
        if (n->num_keys == 1){
            n->B = 1;
            n->num_important_bits = 1;
            n->sketch_size = 1;
            n->sketches[0] = 0;
            n->sketches_word = 0;
            return;
        }

        // Calculamos B e preenchemos o vetor important_bits
        n->B = CalculateB(n);

        // Um sketch aproximado tem O(r^4) bits
        n->sketch_size = n->num_important_bits * n->num_important_bits * n->num_important_bits * n->num_important_bits;
        
        // Para cada chave X, vamos calcular seu sketch aproximado
        for (int i=0; i < n->num_keys; i++){
            // Calculamos o sketching aproximado de cada chave
            n->sketches[i] = ApproxSketching(n, n->keys[i]);
        }

        // Queremos comprimir todos os sketches daquele nó em uma única palavra sketches_word
        // Essa palavra precisa ter um bit 0 espaçando cada um dos sketches, para o rank paralelo funcionar.
        // Os sketches tem O(r^4) bits, então fazemos um shift nessa quantidade, +1 bit para o espaçamento.
        // Note que nossa computação mantém a ordem dos sketches na palavra, o sketch(x_0) é o mais à esquerda.
        n->sketches_word = 0;
        for (int i = 0; i < n->num_keys; i++){
            n->sketches_word = n->sketches[i] | (n->sketches_word << (n->sketch_size+1));
        }
        if (SketchDebug){
            cout << "Sketches Word: ";
            wlp->PrintWord(n->sketches_word,n->sketch_size+1);
        }

        // Seguimos para os filhos de n, caso não seja uma folha
        if (n->isLeaf)
            return;
        for (int i = 0; i < n->num_keys+1; i++)
            Sketching(n->children[i]);

    }

    // Cálculo do rank de uma consulta q entre as chaves de um nó n
    int FusionNodeRank(FusionNode* n, uint128_t q){
        if (SearchDebug){
            cout << "Calculando o rank de " << q << " no nó: ";
            n->PrintNode();
        }
        // Calculamos o Sketch(q)
        uint128_t sketch_q = ApproxSketching(n, q);

        // Mudamos o tamanho da palavra para ser adequado ao tamanho dos sketches e ao número de sketches que temos
        int old_w = wlp->GetWordSize();
        wlp->ChangeWordSize(n->num_keys * (n->sketch_size+1));

        // Fazemos o rank de sketch(q) entre os sketches das chaves, obtendo o número de sketches menores ou iguais a sketch(q)
        // O índice i é dado pelo rank(sketch(q)) - 1, sendo o índice do sketch mais próximo de q.
        int i = max(wlp->ParallelRank(n->sketches_word, sketch_q, n->sketch_size) - 1, 0);
        if (SearchDebug)
            cout << "i: " << i << "\n";

        // Os sketches foram computados nos bits importantes das chaves do nó,
        // então ao buscar pelo Sketch(q) podemos não cair no rank verdadeiro de q.
        // Por isso, fazemos o processo de descompressão de chaves para descobrir em
        // que momento o que encontramos diferiu do verdadeiro pred/succ de q

        // Na perspectiva da trie, queremos encontrar o LCA entre q e x_i (ou q e x_{i+1})
        // pois é ele que nos diz aonde a nossa busca caiu para o lado errado.

        // Na perspectiva dos bits, queremos o LCP.
        // Calculamos l = max {LCP(q,x_i), LCP(q,x_{i+1}).
        // Dizemos que p é esse prefixo de tamanho l e que o índice em que ele termina é y
        wlp->ChangeWordSize(old_w);
        int lcp_i = wlp->LCP(q,n->keys[i]);

        // índice mais próximo de i
        int nxt_i = i + ((i == n->num_keys-1) ? -1 : 1);
        int lcp_nxt_i = wlp->LCP(q,n->keys[nxt_i]);

        int l = max(lcp_i,lcp_nxt_i);
        int y = W - l;    
        uint128_t p = (q >> y) << y;

        if (SearchDebug){
            cout << "p: ";
            wlp->PrintWord(p,n->sketch_size);
        }

        // Caso q seja igual a uma das chaves, ou seja W = l e portanto y = 0,
        // nossa busca pelo sketch(q) já funcionou e não precisamos fazer o resto das operações.
        // O índice da chave de maior lcp que obtemos antes já nos dá o índice da chave mais próxima de q.
        // Como é esperado que seja retornado o rank, somamos um.
        if (y == 0){
            if (lcp_i > lcp_nxt_i) return i+1;
            else return nxt_i+1;
        }

        // Descobrimos o valor do y-1-ésimo bit de q, o primeiro após o fim do prefixo p
        uint128_t y_minus_1 = q & bit_set_in[y-1];

        uint128_t e = 0;
        // Se o y-1-ésimo bit de q é 1, então a chave mais próxima de q está na subárvore
        // do filho esquerdo do lca, sendo o maior elemento dela.
        // Dessa forma, buscamos por e = p011...1, encontrando o predecessor de q
        if (y_minus_1){
            e << 1; // primeiro 0 após o p
            for (int i = 0; i < y-1; i++){
                e = 1 | (e << 1);
            }
        }
        // Se o y-1-ésimo bit de q é 0, então a chave mais próxima de q está na subárvore
        // do filho direito do lca, sendo o menor elemento dela.
        // Dessa forma, buscamos por e = p100...0, encontrando o sucessor de q
        else {
            e = 1; // primeiro 1 após o p
            for (int i = 0; i < y-1; i++){
                e = 0 | (e << 1);
            }
        }
        // Para entender a conta, tome um exemplo com W = 6 e um prefixo p de tamanho l = 3, portanto y = 2.
        // Nesse momento, e = 000011 ou e = 000000, então um simples OR com o prefix = p_00, 
        // onde _ é o valor do y-1-ésimo bit de q, nos dá o e desejado
        e = e | p;
        if (SearchDebug){
            cout << "e: ";
            wlp->PrintWord(e,n->sketch_size);
        }

        uint128_t sketch_e = ApproxSketching(n, e);
        if (SearchDebug){
            cout << "sketch(e): ";
            wlp->PrintWord(sketch_e,n->sketch_size);
        }
        
        wlp->ChangeWordSize(n->num_keys * (n->sketch_size + 1));
        // Obtemos então o rank do sketch(e) entre os sketches das chaves,
        // o número de sketches menores ou iguais ao sketch(e)
        int e_rank = wlp->ParallelRank(n->sketches_word, sketch_e, n->sketch_size);

        // Caso especial em que e = p100...0 é menor ou igual uma das chaves do nó.
        // Isso significa que keys[e_rank-1] >= e é maior que q (lembrando que q = p0...),
        // mas o rank(sketch(e)) contabilizou essa chave.
        // Então o rank(q) que é o que queremos devolver na verdade está uma chave atrás
        if (!y_minus_1 && e_rank > 0 && n->keys[e_rank - 1] >= e) e_rank--;

        wlp->ChangeWordSize(old_w);

        return e_rank;
    }

    // Busca pelo predecessor de q na árvore enraizada em n. 
    // Aqui tomamos a decisão de qual subárvore devemos descer,
    // ou descobrimos qual a chave desse nó que corresponde à nossa busca.
    // O processo de busca envolve a técnica de descompressão de chaves
    int PredecessorRec(FusionNode* n, uint128_t q){
        // Caso especial: nó com apenas uma chave 
        // Não temos um sketch de verdade então fazemos a comparação diretamente
        if (n->num_keys == 1){
            int key = static_cast<int64_t>(n->keys[0]);
            // Se a consulta é menor que a única chave do nó, devolvemos o valor especial
            if (q <= key) return -1;
            else return key;
        }

        int q_rank = FusionNodeRank(n, q);

        if (SearchDebug) {
            cout << "rank(q): " << q_rank << "\n";   
        }

        // Primeiro caso: a chave q foi encontrada neste nó:
        if (q_rank > 0 && n->keys[q_rank-1] == q){
            // Se não estamos em uma folha, seguimos a busca na subárvore esquerda
            if (!n->isLeaf) return PredecessorRec(n->children[q_rank-1],q);
            // Se estamos em uma folha, mas q é menor que todas as outras chaves,
            // devolvemos o valor especial -1
            if (q_rank-1 == 0) return -1;
            // Por fim, o caso em que o predecessor é a chave anterior da folha
            return static_cast<int64_t>(n->keys[q_rank-2]);
        }

        // Segundo caso: a chave não está no nó atual
        // O candidato a predecessor é a chave de índice rank(q)-1
        int candidate;
        if (q_rank == 0) candidate = -1;
        else candidate = static_cast<int64_t>(n->keys[q_rank-1]);

        // Se é uma folha, o candidato já é nossa resposta
        if (n->isLeaf)
            return candidate;

        // Se não, descemos para a subárvore correspondente
        int ans = PredecessorRec(n->children[q_rank], q);

        // Se veio um valor especial, não há chaves menores que q na subárvore
        // Então usamos o candidato aqui desse nó
        if (ans == -1) ans = candidate;

        return ans;
    }

    // Busca pelo sucessor de q na árvore enraizada em n. 
    // Aqui tomamos a decisão de qual subárvore devemos descer,
    // ou descobrimos qual a chave desse nó que corresponde à nossa busca.
    // O processo de busca envolve a técnica de descompressão de chaves
    int SucessorRec(FusionNode* n, uint128_t q){
        // Caso especial: nó com apenas uma chave
        if (n->num_keys == 1){
            int key = static_cast<int64_t>(n->keys[0]);
            // Se a consulta é maior que a única chave do nó, devolvemos o valor especial
            if (q >= key) return -1;
            else return key;
        }

        int q_rank = FusionNodeRank(n, q);

        if (SearchDebug) {
            cout << "rank(q): " << q_rank << "\n";   
        }

        // Primeiro caso: a chave q foi encontrada neste nó:
        if (q_rank < n->num_keys && n->keys[q_rank] == q){
            // Se não estamos em uma folha, seguimos a busca na subárvore
            if (!n->isLeaf) return SucessorRec(n->children[q_rank+1],q);
            // Se estamos em uma folha, mas q é maior que todas as chaves,
            // devolvemos o valor especial -1
            if (q_rank == n->num_keys) return -1;
            // Por fim, o caso em que o sucessor é uma das chaves da folha
            return static_cast<int64_t>(n->keys[q_rank+1]);
        }

        // Segundo caso: a chave não está no nó atual
        // O candidato a sucessor é a chave de índice rank(q)
        int candidate;
        if (q_rank == n->num_keys) candidate = -1;
        else candidate = static_cast<int64_t>(n->keys[q_rank]);

        // Se é uma folha, o candidato já é nossa resposta
        if (n->isLeaf)
            return candidate;

        // Se não, descemos para a subárvore correspondente
        int ans = SucessorRec(n->children[q_rank], q);

        // Se veio um valor especial, não há chaves maiores que q na subárvore
        // Então usamos o candidato aqui desse nó
        if (ans == -1) ans = candidate;

        return ans;
    }

    // Função recursiva para impressão de nós com a indentação determinada
    void PrintRec(FusionNode* n, const std::string& indent){
        if (n->isLeaf){
            n->PrintNode(indent);
            return;
        }
        int t = (n->num_keys+1)/2;
        for (int i = t; i < k+1; i++){
            PrintRec(n->children[i], indent + "   ");
        }
        n->PrintNode(indent);
        for (int i = 0; i < t; i++){
            PrintRec(n->children[i], indent + "   ");
        }
    }

public:
    FusionTree(vector<uint128_t>& chaves, vector<int> debugs, int WordSize){
        wlp = new WLP();
        W = WordSize;
        wlp->ChangeWordSize(W);

        BTreeDebug = debugs[0];
        SketchDebug = debugs[1];
        SearchDebug = debugs[2];
        wlp->ChangeDebugLevel(debugs[3]);

        bit_set_in.resize(W+1);

        //k = pow(W, 1.0/5.0);
        
        // Na teoria, deveríamos usar k = W^(1/5), mas para inteiros até mesmo de 128 bits 
        // isso ainda nos daria apenas 2 chaves por nó. 
        // A operação SplitChild da B-Tree requer um nó com pelo menos 3 chaves.
        // Então, decidi fixar k = 3. Com isso, um nó pode ter no máximo r < k = 2 bits importantes.
        // um sketch aproximado ocupa O(r^4) bits, ou seja, no máximo 16 bits.
        // Um sketch_word, contendo os sketches aproximados de todas as chaves de um nó espaçados por um bit,
        // ocupa k(r^4+1), no máximo 51 bits. 
        // Dessa forma, um W = 64 é suficiente para nossas operações, além de ser um quadrado perfeito. 
        // Para evitar overflow nas multiplicações, usamos o tipo uint128_t nas variáveis que representam chaves.
        k = 3;
        cout << "Número max de chaves por nó: " << k << "\n";

        root = new FusionNode(k);
        for (int i=0; i < chaves.size(); i++)
            Insert(root, chaves[i]);

        // Pré-calculamos o vetor que contém para cada índice uma bitstring
        // que tem apenas o bit daquele índice setado. 
        // Ex: bit_set_in[4] = 10000
        for (int i=0; i <= W; i++)
            bit_set_in[i] = (uint128_t{1} << i); 

        // Pré-cálculo dos sketches de todas as chaves de todos os nós
        Sketching(root);

        cout << "Fusion Tree inicializada\n";
        Print();
    }

    int Predecessor(uint128_t q){
        return PredecessorRec(root, q);
    }

    int Sucessor(uint128_t q){
        return SucessorRec(root, q);
    }

    void ChangeDebugLevel(){
        cout << "\n";
        cout << "Insira o novo nível de debug do sketching\n";
        cout << "0: Nenhum debug\n";
        cout << "1: Ativado\n";
        cout << "Input debug: ";
        cin >> SketchDebug;

        cout << "Insira o novo nível de debug das operações de predecessor/sucessor\n";
        cout << "0: Nenhum debug\n";
        cout << "1: Ativado\n";
        cout << "Input debug: ";
        cin >> SearchDebug;

        cout << "Insira o novo nível de debug das operações de WLP\n";
        cout << "0: Nenhum debug\n";
        cout << "1: Debug apenas do MSB\n";
        cout << "2: Debug de todas as operações\n";
        cout << "Input debug: ";
        int WLPDebug; cin >> WLPDebug;

        wlp->ChangeDebugLevel(WLPDebug);
    }

    void Print(){
        int t = (root->num_keys+1)/2;
        for (int i = t; i < root->num_keys+1; i++){
            PrintRec(root->children[i], "   ");
        }
        root->PrintNode();
        for (int i = 0; i < t; i++){
            PrintRec(root->children[i], "   ");
        }
    }
};

void FTPrintPrompt(){
    cout << "--------------------------------\n";
    cout << "1: Deletar a Fusion Tree atual e inicalizar uma nova\n";
    cout << "2 X: Consultar o prededecessor de X\n";
    cout << "3 X: Consultar o sucessor de X\n";
    cout << "4: Imprimir a àrvore\n";
    cout << "5: Alterar o nível de debug\n";
    cout << "6: Sair\n";
    cout << "Input operação: ";
}

vector<uint128_t> InitializePrompt(int W){
    cout << "INICIALIZAÇÃO DA FUSION TREE\n";
    cout << "0: Teste padrão com conjunto pré-definido\n";
    cout << "1: Teste personalizado, insira os inteiros do conjunto um a um\n";
    cout << "Input operação: ";

    int op; cin >> op;

    vector<uint128_t> chaves;
    
    if (op == 0){
        chaves = {5,2,4,11,7,15,13,1,3};
    }
    else if (op == 1) {
        cout << "Insira um conjunto de inteiros de 0 até " << pow(2,W) << ".\n";
        cout << "Digite o inteiro desejado e envie com enter. Insira -1 para parar.\n";

        int X;
        while(cin >> X){
            if (X < 0) break;
            else chaves.push_back(X);
        }
    }

    return chaves;
}

vector<int> InitializeDebugsPrompt(){
    cout << "\n";
    cout << "Insira o nível de debug da inicalização da BTree\n";
    cout << "0: Nenhum debug\n";
    cout << "1: Ativado\n";
    cout << "Input debug: ";
    int BTreeDebug; cin >> BTreeDebug;

    cout << "Insira o nível de debug para o sketching\n";
    cout << "0: Nenhum debug\n";
    cout << "1: Ativado\n";
    cout << "Input debug: ";
    int SketchDebug; cin >> SketchDebug;

    cout << "Insira o nível de debug das operações de predecessor/sucessor\n";
    cout << "0: Nenhum debug\n";
    cout << "1: Ativado\n";
    cout << "Input debug: ";
    int SearchDebug; cin >> SearchDebug;

    cout << "Insira o nível de debug das operações de WLP\n";
    cout << "0: Nenhum debug\n";
    cout << "1: Debug apenas do MSB\n";
    cout << "2: Debug de todas as operações\n";
    cout << "Input debug: ";
    int WLPDebug; cin >> WLPDebug;

    vector<int> debugs = {BTreeDebug, SketchDebug, SearchDebug, WLPDebug};

    return debugs;
}

int main(int argc, char** argv){

    WLP* wlp = new WLP();
    int W = wlp->GetWordSize();
    cout << "--------- Fusion Tree ----------\n";
    cout << "O W atual é " << W << ". Insira um novo W para alterar seu valor ou 0 para mantê-lo.\n";
    cout << "O W máximo é 64 e é recomendado que seja um quadrado perfeito.\n";
    cout << "Input W: ";

    int new_w; cin >> new_w;
    if (new_w) W = new_w;

    FusionTree* FT;

    int op;

    uint128_t X;
    bool exit = false;

    vector<uint128_t> chaves = InitializePrompt(W);
    
    cout << "S = {";
    for (int i = 0; i < chaves.size()-1; i++)
        cout << chaves[i] << ",";
    cout << chaves[chaves.size()-1] << "}\n";

    vector<int> debugs = InitializeDebugsPrompt();

    FT = new FusionTree(chaves, debugs, W);

    FTPrintPrompt();

    int pred, succ;

    while(!exit && cin >> op){
        switch (op)
        {
        case 1:
            chaves = InitializePrompt(W);
            debugs = InitializeDebugsPrompt();
            FT = new FusionTree(chaves, debugs, W);
            break;
        case 2:
            cin >> X;
            pred = FT->Predecessor(X);
            cout << ((pred == -1) ? "-inf" : to_string(pred)) << endl;
            break;
        case 3:
            cin >> X;
            succ = FT->Sucessor(X);
            cout << ((succ == -1) ? "+inf" : to_string(succ)) << endl;
            break;
        case 4:
            FT->Print();
            break;
        case 5:
            FT->ChangeDebugLevel();
            break;
        case 6:
            exit = true;
            break;    
        }  
        if (!exit) FTPrintPrompt();
    }
}