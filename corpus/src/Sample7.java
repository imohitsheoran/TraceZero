public class Sample7 {
    private final int value = 7;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample7().add(1));
    }
}
