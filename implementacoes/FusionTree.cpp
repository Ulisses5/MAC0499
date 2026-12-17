// Ulisses Paixão Cordeiro
// Versão Inicial - Word Level Parallelism

// A classe WLP reúne diferentes técnicas de manipulação
// de bits para obter resultados interessantes em tempo constante

#include <bits/stdc++.h>
#include "WLP.hpp"

using namespace std;

class FusionNode{
public:
    unsigned int* keys;
    unsigned int* sketches;

    unsigned int min;
    unsigned int max;

    int num_keys;

    FusionNode** children;

    bool isLeaf;

    FusionNode(int max_keys) {
        keys = new unsigned int [max_keys]; 
        sketches = new unsigned int [max_keys];
        children = new FusionNode* [max_keys + 1];
        num_keys = 0;
        isLeaf = true;
    }

    int NodeKeyRank(unsigned int X){
        // binary search rank
    }

};

class FusionTree {
private:

    // Número max de chaves
    int k;
    // Nível de debug
    int debug;

    WLP* wlp;

    FusionNode* root;

    // Vetor que contém os índices dos bits importantes de um nó, que diferenciam suas chaves.
    // É usado múltiplas vezes, tendo seus valores mudados durante o processo de compressão 
    // de chaves de cada um dos nós.
    int* important_bits;

    // Salva o número de bits importantes de um nó, r.
    int num_important_bits;

    // Vetor pré-calculado de forma que bit_set_in[idx] é uma bitstring em que apenas o bit
    // de índice idx está setado.
    int* bit_set_in = new int[W];

    // Dado um nó b, seu i-ésimo filho a está com a capacidade máxima de chaves,
    // então o dividimos em dois.
    //     b            b
    //    /            / \
    //   a            a   c
    void SplitChild(FusionNode* b, int i){
        FusionNode* c = new FusionNode(k);
        FusionNode* a = b->children[i];

        if (debug > 2){
            cout << "b: ";
            PrintNode(b);
            cout << "a: ";
            PrintNode(a);
        }

        c->isLeaf = a->isLeaf;

        // Nó a tem k chaves. Se não é folha, tem k+1 filhos.
        // Definimos que k = 2t - 1, então queremos reduzir
        // a para t filhos (e portanto t-1 chaves).
        int t = floor((k+1)/2);

        // c terá também a mesma quantidade nova de chaves de a, t-1.
        // A exceção é caso em que k é par, então um deles precisa ter uma chave a mais.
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

        if (debug > 2){
            cout << "a: ";
            PrintNode(a);
            cout << "b: ";
            PrintNode(b);
            cout << "c: ";
            PrintNode(c);
        }
    }

    void InsertNonFull(FusionNode* n, unsigned int X){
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

    void Insert(FusionNode* n, unsigned int X){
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

    // Calcula o sketch aproximado de uma chave X
    unsigned int ApproxSketching(unsigned int B, unsigned int X){
        // X': bitstring que preserva apenas os bits importantes de X,
        // os de índice b_i. Portanto, fazemos B AND X.
        unsigned int X_ = B & X;

        // Agora vamos usar um multiplicador M para espalhar os bits importantes de X
        // de forma previsível, fazendo x' vezes M.
        // O objetivo é obter uma compressão final de tamanho O(r^4) = O(W^(4/5))

        // M: bitstring que tem apenas os bits m_0, m_1, ... , m_{r-1} setados
        // Vamos escolher M de forma que:
        // (1) b_i + m_j são distintos mod r^3 para qualquer i e j
        // (2) b_0 + m_0 < b_1 + m_1 < ... < b_{r-1} + m_{r-1}, preservando a ordem dos bits importantes
        // (3) (b_{r-1} + m_{r-1}) - (b_0 + m_0) = O(r^4) = O(W^(4/5)), para que o tamanho da compressão seja pequeno
        int* m_indices = new int [num_important_bits];

        // pré-calculamos r^3
        int num_important_bits_cubed = num_important_bits * num_important_bits * num_important_bits;

        // a bitstring forbidden tem bits setados nas posições que não podemos usar como m_j,
        // pois causariam colisões com os outros b_i e m_j, para qualquer i,j
        unsigned int forbidden = 0;

        // Para cada bit importante b_i
        for (int i = 0; i < num_important_bits; i++){
            // vamos escolher seu par m_i
            // para isso, vamos percorrer forbidden buscando um bit que não dê conflitos
            for (int idx = 0; idx < num_important_bits_cubed; idx++){
                // se encontramos um posição que não vai dar colisão, vamos usá-la
                if (!(forbidden & bit_set_in[idx])){
                    // setamos então m_i como idx
                    m_indices[i] = idx;

                    // agora, precisamos marcar todas as posições que podem gerar colisões com esse novo m_i. 
                    // Ou seja, para quaisquer j,k,l temos que garantir que b_j + m_i != b_k + m_l 
                    // Vamos dizer que essa posição proibida m_l se chama p, então precisamos garantir que
                    // p != b_j + m_i - b_k para todo j,k (lembrando que i está fixo aqui, m_i = idx)
                    for (int j = 0; j < num_important_bits; j++){
                        for (int k = 0; k < num_important_bits; k++){
                            // pegamos apenas os índices positivos
                            if ((important_bits[j] + idx - important_bits[k]) >= 0)
                                forbidden = forbidden | bit_set_in[important_bits[j] + idx - important_bits[k]];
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
        for (int i = 0; i < num_important_bits; i++){
            m_indices[i] = m_indices[i] + floor((W - important_bits[i] + i*num_important_bits_cubed)/num_important_bits_cubed)*num_important_bits_cubed;
        }

        // Para formar M de fato, nos adiantamos em fazer um shift para direita de m_0 bits,
        // evitando que a multiplicação de x' por M ultrapasse o tamanho da palavra, mantendo
        // o resultado apenas nos bits de 0 até O(r^4)
        unsigned int M = 0;
        for (int i = 0; i < num_important_bits; i++){
            M = M | (1 << (m_indices[i] - m_indices[0]));
        }

        // Também para evitar essa ultrapassagem, fazemo um shift em x' de b_0 bits
        X_ = X_ >> important_bits[0];

        // Por fim, podemos de fato fazer a multiplicação que nos dará b_i+m_i espaçados como gostaríamos
        unsigned int sketch = M * X_;

        // Queremos uma máscara que preserva apenas os bits que nos interessam, lembrando do shift em b_0 + m_0
        unsigned int SketchMask = 0;
        for (int i = 0; i < num_important_bits; i++){
            SketchMask = SketchMask | (1 << (important_bits[i] + m_indices[i] - (important_bits[0] + m_indices[0])));
        }

        if (debug){ 
            cout << "SktchMask: ";
            wlp->PrintWord(bitset<W>(SketchMask),k);
        }

        // Por fim, aplicamos essa máscara no nosso resultado
        // Esse é o sketch aproximado da chave X
        sketch = sketch & SketchMask;

        return sketch;
    }

    // Rotina para o cálculo de B e preenchimento do vetor important_bits em relação ao nó n
    // B é uma palavra que tem apenas os bits importantes, que diferenciam as chaves do nó n,
    // setados. Os índices desses bits são salvos no vetor important_bits
    // Esse pré-processamento leva tempo O(k^2).
    unsigned int CalculateB(FusionNode* n){
        unsigned int B = 0;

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
        num_important_bits = 0;
        for (int i = 0; i < n->num_keys; i++){
            // se o bit está setado, salvamos seu índice
            if (B & bit_set_in[i]){
                important_bits[num_important_bits] = i; 
                num_important_bits++;
            }
        }

        if (debug){
            cout << "B: ";
            wlp->PrintWord(bitset<W>(B),k);
        }

        return B;
    }

    // Calcula o sketch aproximado de todas as chaves de um nó
    // Se chama recursivamente para percorrermos todos os nós
    void Sketching(FusionNode* n){
        if (debug){
            cout << "Chaves do nó" << "\n";
            for (int i=0; i < n->num_keys; i++){
                cout << i << ": ";
                wlp->PrintWord(bitset<W>(n->keys[i]),k);
            }
        }

        // B: bitstring em que todo bit de índice b_i vale 1 e o restante vale zero
        // b_0, b_1, ... , b_{r-1} são os índices dos bits importantes das chaves do nó n, que as diferenciam
        // salvamos esse índices no vetor important_bits
        unsigned int B = CalculateB(n);
        
        // Para cada chave X, vamos calcular seu sketch aproximado
        for (int i=0; i < n->num_keys; i++){
            if (debug){
                cout << "x: ";
                wlp->PrintWord(bitset<W>(n->keys[i]),k);
            }

            n->sketches[i] = ApproxSketching(B, n->keys[i]);

            if (debug){
                cout << "Sketch(x): ";
                wlp->PrintWord(bitset<W>(n->sketches[i]),k);
            }
        }
        
        // Seguimos para os filhos de n
        if (n->isLeaf)
            return;
        for (int i = 0; i < n->num_keys+1; i++)
            Sketching(n->children[i]);

    }

    void PrintNode(FusionNode* n, const std::string& indent = ""){
        cout << indent;
        for (int i = 0; i < n->num_keys; i++)
            cout << n->keys[i] << " ";
        cout << "\n";
    }

    void PrintRec(FusionNode* n, const std::string& indent){
        if (n->isLeaf){
            PrintNode(n, indent);
            return;
        }
        int t = (n->num_keys+1)/2;
        for (int i = t; i < k+1; i++){
            PrintRec(n->children[i], indent + "   ");
        }
        PrintNode(n, indent);
        for (int i = 0; i < t; i++){
            PrintRec(n->children[i], indent + "   ");
        }
    }

public:
    FusionTree(vector<unsigned int>& chaves){
        wlp = new WLP();
        wlp->ChangeDebugLevel(0);

        // Fixamos k = W^(1/5)
       // k = pow(W, 1/5);
        k = 4;
        cout << "Número max de chaves por nó: " << k << "\n";

        debug = 1;

        root = new FusionNode(k);
        for (int i=0; i < chaves.size(); i++)
            Insert(root, chaves[i]);

        // Cada nó tem no máximo k chaves.
        // Se o número de chaves em um nó é num_keys, o número de bits importantes r será r < num_keys. 
        // Mas para simplificar vamos alocar k posições e utilizar o mesmo vetor para todos os nós
        important_bits = new int [k];

        // Pré-calculamos o vetor que contém para cada índice uma bitstring
        // que tem apenas o bit daquele índice setado. 
        // Ex: bit_set_in[5] = 10000
        for (int i=0; i < W; i++)
            bit_set_in[i] = (1 << i); 

        Sketching(root);

    }

    int Predecessor(unsigned int X){
        return X;
    }

    int Sucessor(unsigned int X){
        return X;
    }

    void Print(){
        int t = (root->num_keys+1)/2;
        for (int i = t; i < root->num_keys+1; i++){
            PrintRec(root->children[i], "   ");
        }
        PrintNode(root);
        for (int i = 0; i < t; i++){
            PrintRec(root->children[i], "   ");
        }
    }
};

void FTPrintPrompt(){
    cout << "--------------------------------\n";
    cout << "1: Inicializar a Fusion Tree\n";
    cout << "2 X: Consultar o prededecessor de X\n";
    cout << "3 X: Consultar o sucessor de X\n";
    cout << "4: Imprimir a àrvore\n";
    cout << "5: Sair\n";
    cout << "Input operação: ";
}

vector<unsigned int> InitializePrompt(){
    cout << "--------- Fusion Tree ----------\n";
    cout << "O W atual é " << W << ". Altere seu valor em WLP.hpp\n";
    cout << "0: Teste padrão com conjunto pré-definido\n";
    cout << "1: Teste personalizado, insira os inteiros do conjunto um a um\n";
    cout << "Input operação: ";

    int op; cin >> op;

    vector<unsigned int> chaves;
    
    if (op == 0){
        chaves = {5,2,4,11,7,15,13,1,3};
    }
    else if (op == 1) {
        cout << "Insira um conjunto de inteiros de 0 até " << pow(2,W) << ".\n";
        cout << "Insira o inteiro desejado e envie com enter. Insira -1 para parar.\n";

        int X;
        while(cin >> X){
            if (X < 0) break;
            else chaves.push_back(X);
        }
    }

    return chaves;
}

int main(int argc, char** argv){

    FusionTree* FT;

    int op;

    unsigned int X;
    bool exit = false;

    vector<unsigned int> chaves = InitializePrompt();
    
    cout << "S = {";
    for (int i = 0; i < chaves.size()-1; i++)
        cout << chaves[i] << ",";
    cout << chaves[chaves.size()-1] << "}\n";

    FTPrintPrompt();

    while(!exit && cin >> op){
        switch (op)
        {
        case 1:
            FT = new FusionTree(chaves);
            break;
        case 2:
            cin >> X;
            cout << FT->Predecessor(X) << endl;
            break;
        case 3:
            cin >> X;
            cout << FT->Sucessor(X) << endl;
            break;
        case 4:
            FT->Print();
            break;
        case 5:
            exit = true;
            break;    
        }  
        if (!exit) FTPrintPrompt();
    }
}